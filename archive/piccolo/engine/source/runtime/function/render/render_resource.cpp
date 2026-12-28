#include "runtime/function/render/render_resource.h"
#include "runtime/core/base/macro.h"
#include "runtime/function/render/render_asset_image.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <algorithm>
#include <cmath>
#include <stb_image.h>
#include <stdexcept>
#include <utility>

namespace Piccolo
{
    namespace
    {
        using CubeFaces = std::array<std::shared_ptr<TextureData>, 6>;

        void destroyEnvironmentImages(VulkanRHI& rhi, IBLResource& ibl, ColorGradingResource& lut)
        {
            destroyAssetImage(rhi,
                              ibl._irradiance_texture_image,
                              ibl._irradiance_texture_image_view,
                              ibl._irradiance_texture_image_allocation);
            destroyAssetImage(rhi,
                              ibl._specular_texture_image,
                              ibl._specular_texture_image_view,
                              ibl._specular_texture_image_allocation);
            destroyAssetImage(rhi, ibl.secondary_specular, ibl.secondary_specular_view, ibl.secondary_specular_allocation);
            destroyAssetImage(rhi, ibl.secondary_irradiance, ibl.secondary_irradiance_view, ibl.secondary_irradiance_allocation);
            destroyAssetImage(rhi,
                              ibl._brdfLUT_texture_image,
                              ibl._brdfLUT_texture_image_view,
                              ibl._brdfLUT_texture_image_allocation);
            destroyAssetImage(rhi,
                              lut._color_grading_LUT_texture_image,
                              lut._color_grading_LUT_texture_image_view,
                              lut._color_grading_LUT_texture_image_allocation);
            lut = {};
        }

        void
        uploadCube(RHI& rhi, const CubeFaces& faces, RHIImage*& image, RHIImageView*& view, VmaAllocation& allocation)
        {
            std::array<void*, 6> pixels {};
            for (size_t i = 0; i < faces.size(); ++i)
                pixels[i] = faces[i]->m_pixels;
            const auto& face = *faces.front();
            const auto  mips = static_cast<uint32_t>(std::log2(face.m_width)) + 1;
            rhi.createCubeMap(image, view, allocation, face.m_width, face.m_height, pixels, face.m_format, mips);
        }
    } // namespace

    void RenderResource::clear()
    {
        if (!m_environment_rhi)
            return;
        auto& rhi = static_cast<VulkanRHI&>(*m_environment_rhi);
        vkDeviceWaitIdle(rhi.m_device);
        auto& ibl = m_global_render_resource._ibl_resource;
        destroyEnvironmentImages(rhi, ibl, m_global_render_resource._color_grading_resource);
        for (auto* sampler :
             {ibl._brdfLUT_texture_sampler, ibl._irradiance_texture_sampler, ibl._specular_texture_sampler})
        {
            if (sampler)
            {
                rhi.destroySampler(sampler);
                delete static_cast<VulkanSampler*>(sampler);
            }
        }
        ibl = {};
        clearCachedAssets();

        auto&      storage = m_global_render_resource._storage_buffer;
        const auto release = [&](RHIBuffer*& buffer, RHIDeviceMemory*& memory, void* mapped = nullptr) {
            if (mapped)
                rhi.unmapMemory(memory);
            if (buffer)
                rhi.destroyBuffer(buffer);
            if (memory)
                rhi.freeMemory(memory);
        };
        release(storage._global_upload_ringbuffer,
                storage._global_upload_ringbuffer_memory,
                storage._global_upload_ringbuffer_memory_pointer);
        release(storage._global_null_descriptor_storage_buffer, storage._global_null_descriptor_storage_buffer_memory);
        storage = {};
        m_environment_rhi.reset();
    }

    void RenderResource::uploadGlobalRenderResource(std::shared_ptr<RHI> rhi, LevelResourceDesc desc)
    {
        if (m_environment_rhi)
        {
            if (!replaceEnvironment(std::move(rhi), desc))
                throw std::runtime_error("Failed to load environment textures");
            return;
        }
        if (!rhi)
            throw std::runtime_error("Failed to load environment textures");
        RHIPhysicalDeviceProperties properties {};
        rhi->getPhysicalDeviceProperties(&properties);
        if (!uploadEnvironment(*rhi, desc, properties.limits))
            throw std::runtime_error("Failed to load environment textures");
        m_environment_rhi = std::move(rhi);
        try
        {
            createIBLSamplers(*m_environment_rhi, properties.limits);
            createAndMapStorageBuffer(*m_environment_rhi, properties.limits);
        }
        catch (...)
        {
            clear();
            throw;
        }
    }

    bool RenderResource::replaceEnvironment(std::shared_ptr<RHI> rhi, const LevelResourceDesc& desc)
    {
        if (!rhi || (m_environment_rhi && m_environment_rhi != rhi))
            return false;
        RHIPhysicalDeviceProperties properties {};
        rhi->getPhysicalDeviceProperties(&properties);
        if (!uploadEnvironment(*rhi, desc, properties.limits))
            return false;
        m_environment_rhi = std::move(rhi);
        return true;
    }

    bool RenderResource::uploadEnvironment(RHI& rhi, const LevelResourceDesc& desc, const RHIPhysicalDeviceLimits& limits)
    {
        auto& vk = static_cast<VulkanRHI&>(rhi);
        // Stage images separately so validation or upload failure never tears down the active environment.
        IBLResource next {};
        ColorGradingResource grading {};
        try
        {
            const auto load_hdr = [&](const std::string& file) {
                // stbi_loadf also accepts LDR images by converting their samples.
                const auto path = g_runtime_global_context.m_asset_manager->getFullPath(file).generic_string();
                if (file.empty() || !stbi_is_hdr(path.c_str()))
                    throw std::runtime_error("Missing or invalid environment HDR file: " + file);
                auto image = loadTextureHDR(file);
                if (!image || !image->isValid() || !image->m_width || !image->m_height ||
                    image->m_width > limits.maxImageDimension2D || image->m_height > limits.maxImageDimension2D ||
                    image->m_format != RHI_FORMAT_R32G32B32A32_SFLOAT)
                    throw std::runtime_error("Invalid environment HDR image: " + file);
                return image;
            };
            const auto load_cube = [&](const auto& map) {
                // Engine space is Z-up. Cubemap faces use +X, -X, +Z, -Z, +Y, -Y.
                CubeFaces faces {load_hdr(map.m_positive_x_map), load_hdr(map.m_negative_x_map),
                                 load_hdr(map.m_positive_z_map), load_hdr(map.m_negative_z_map),
                                 load_hdr(map.m_positive_y_map), load_hdr(map.m_negative_y_map)};
                const auto size = faces.front()->m_width;
                for (const auto& face : faces)
                    if (size > limits.maxImageDimensionCube || face->m_width != size || face->m_height != size)
                        throw std::runtime_error("Invalid cubemap face dimensions: " + map.m_positive_x_map);
                return faces;
            };

            const auto& ibl_desc = desc.m_ibl_resource_desc;
            const auto irradiance = load_cube(ibl_desc.m_skybox_irradiance_map);
            const auto specular = load_cube(ibl_desc.m_skybox_specular_map);
            const auto brdf = load_hdr(ibl_desc.m_brdf_map);
            CubeFaces secondary_irradiance {}, secondary_specular {};
            if (!ibl_desc.m_secondary_profile.empty())
            {
                // Only borrow the two cubes. Never follow references recursively.
                GlobalRenderingRes other {};
                if (!g_runtime_global_context.m_asset_manager->loadAsset(ibl_desc.m_secondary_profile, other))
                    throw std::runtime_error("Invalid secondary environment: " + ibl_desc.m_secondary_profile);
                secondary_irradiance = load_cube(other.m_skybox_irradiance_map);
                secondary_specular = load_cube(other.m_skybox_specular_map);
            }
            const auto& lut_desc = desc.m_color_grading_resource_desc;
            if (!std::isfinite(lut_desc.m_color_grading_strength))
                throw std::runtime_error("Invalid color grading strength");
            const float strength = std::clamp(lut_desc.m_color_grading_strength, 0.f, 1.f);

            std::shared_ptr<TextureData> lut;
            if (!lut_desc.m_color_grading_map.empty())
                lut = loadTexture(lut_desc.m_color_grading_map);
            if (!lut || !lut->isValid() || lut->m_format != RHI_FORMAT_R8G8B8A8_UNORM ||
                lut->m_height < 2 || lut->m_width > limits.maxImageDimension2D ||
                lut->m_width != uint64_t(lut->m_height) * lut->m_height)
            {
                // Keep the startup fallback for legacy profiles. A bad replacement
                // must leave the active environment and its descriptors untouched.
                if (strength > 0.f || !lut_desc.m_color_grading_map.empty())
                {
                    if (m_environment_rhi)
                        throw std::runtime_error("Invalid color grading strip: " + lut_desc.m_color_grading_map);
                    LOG_WARN("Missing or invalid color grading strip, disabling color grading");
                }
                lut.reset();
            }
            if (strength == 0.f)
                lut.reset();
            if (lut)
            {
                // The LUT stores RGB only. Encode its blend weight in unused alpha.
                auto* rgba = static_cast<uint8_t*>(lut->m_pixels);
                const auto alpha = static_cast<uint8_t>(strength * 255.f + 0.5f);
                const auto pixels = size_t(lut->m_width) * lut->m_height;
                for (size_t i = 0; i < pixels; ++i)
                    rgba[i * 4 + 3] = alpha;
            }

            // Finish validating CPU data before allocating any replacement images.
            uploadCube(rhi, irradiance, next._irradiance_texture_image, next._irradiance_texture_image_view,
                       next._irradiance_texture_image_allocation);
            uploadCube(rhi, specular, next._specular_texture_image, next._specular_texture_image_view,
                       next._specular_texture_image_allocation);
            if (!ibl_desc.m_secondary_profile.empty())
            {
                uploadCube(rhi, secondary_irradiance, next.secondary_irradiance, next.secondary_irradiance_view,
                           next.secondary_irradiance_allocation);
                uploadCube(rhi, secondary_specular, next.secondary_specular, next.secondary_specular_view,
                           next.secondary_specular_allocation);
            }
            rhi.createGlobalImage(next._brdfLUT_texture_image, next._brdfLUT_texture_image_view,
                                   next._brdfLUT_texture_image_allocation, brdf->m_width, brdf->m_height,
                                   brdf->m_pixels, brdf->m_format, 1);
            // A one-texel image selects passthrough while keeping the descriptor valid.
            uint32_t placeholder = 0;
            rhi.createGlobalImage(grading._color_grading_LUT_texture_image,
                                   grading._color_grading_LUT_texture_image_view,
                                   grading._color_grading_LUT_texture_image_allocation,
                                   lut ? lut->m_width : 1, lut ? lut->m_height : 1,
                                   lut ? lut->m_pixels : &placeholder, RHI_FORMAT_R8G8B8A8_UNORM, 1);

            if (m_environment_rhi && vkDeviceWaitIdle(vk.m_device) != VK_SUCCESS)
                throw std::runtime_error("Failed to wait for previous environment draws");
        }
        catch (const std::exception& error)
        {
            destroyEnvironmentImages(vk, next, grading);
            LOG_ERROR("Environment upload failed: {}", error.what());
            return false;
        }

        // Commit only after previous draws have finished. Samplers outlive each environment;
        // after the swaps, the staging objects hold the retired images for destruction.
        auto& current = m_global_render_resource._ibl_resource;
        next._brdfLUT_texture_sampler = current._brdfLUT_texture_sampler;
        next._irradiance_texture_sampler = current._irradiance_texture_sampler;
        next._specular_texture_sampler = current._specular_texture_sampler;
        std::swap(current, next);
        std::swap(m_global_render_resource._color_grading_resource, grading);
        destroyEnvironmentImages(vk, next, grading);
        return true;
    }

    void RenderResource::createIBLSamplers(RHI& rhi, const RHIPhysicalDeviceLimits& limits)
    {
        RHISamplerCreateInfo samplerInfo{};
        samplerInfo.sType = RHI_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = RHI_FILTER_LINEAR;
        samplerInfo.minFilter = RHI_FILTER_LINEAR;
        samplerInfo.addressModeU = RHI_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV = RHI_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW = RHI_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.anisotropyEnable = RHI_TRUE;
        samplerInfo.maxAnisotropy = limits.maxSamplerAnisotropy;
        samplerInfo.borderColor = RHI_BORDER_COLOR_INT_OPAQUE_BLACK;
        samplerInfo.unnormalizedCoordinates = RHI_FALSE;
        samplerInfo.compareEnable = RHI_FALSE;
        samplerInfo.compareOp = RHI_COMPARE_OP_ALWAYS;
        samplerInfo.mipmapMode = RHI_SAMPLER_MIPMAP_MODE_LINEAR;
        auto& ibl = m_global_render_resource._ibl_resource;
        if (!rhi.createSampler(&samplerInfo, ibl._brdfLUT_texture_sampler))
            throw std::runtime_error("vk create sampler");

        samplerInfo.maxLod = 8.f;
        if (!rhi.createSampler(&samplerInfo, ibl._irradiance_texture_sampler) ||
            !rhi.createSampler(&samplerInfo, ibl._specular_texture_sampler))
            throw std::runtime_error("vk create sampler");
    }
} // namespace Piccolo
