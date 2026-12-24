#include "editor/include/editor_ui.h"
#include "editor/include/animation_edit.h"
#include "editor/include/editor_global_context.h"
#include "editor/include/editor_scene_manager.h"
#include "editor/include/editor_widgets.h"
#include "runtime/function/framework/component/animation/animation_component.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace Piccolo
{
    using namespace EditorWidgets;

    namespace
    {
        constexpr const char* gaitNames[] = {"Idle", "Walk", "Run"};

        const char* filename(const std::string& path)
        {
            const auto slash = path.find_last_of("/\\");
            return path.c_str() + (slash == std::string::npos ? 0 : slash + 1);
        }

        void drawPlayback(AnimationComponent& animation)
        {
            const auto& layers = animation.layers();
            const bool locomotion = animation.locomotionEnabled();
            const float gap = ImGui::GetStyle().ItemSpacing.x;
            const float width = ImGui::GetContentRegionAvail().x;
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(accent), "PREVIEW");
            ImGui::SameLine();
            ImGui::TextDisabled("%d bones", animation.getSkeleton().getBonesCount());
            ImGui::SameLine();
            if (ImGui::SmallButton("Reset"))
                animation.resetPlayback();
            ImGui::SetItemTooltip("Restore normal playback at the authored start. Preview controls are not saved.");

            auto* scene = g_editor_global_context.m_scene_manager;
            if (ImGui::GetItemRectMax().x + gap + ImGui::CalcTextSize("Show axes").x +
                    2 * ImGui::GetStyle().FramePadding.x <= ImGui::GetCursorScreenPos().x + width)
                ImGui::SameLine();
            if (ImGui::SmallButton(scene->axisHidden() ? "Show axes" : "Hide axes"))
                scene->setAxisHidden(!scene->axisHidden());
            ImGui::SetItemTooltip("Hide the transform gizmo while inspecting a pose. T, R or C restores it.");

            const int solo = animation.soloLayer();
            if (locomotion)
            {
                const float cell = (width - 3 * gap) / 4;
                for (int i = -1; i < 3; ++i)
                {
                    if (i != -1)
                        ImGui::SameLine();
                    if (ImGui::Selectable(i < 0 ? "Blend" : gaitNames[i], solo == i, 0, {cell, ImGui::GetTextLineHeight()}))
                        animation.soloLayer(i);
                    if (i >= 0)
                        ImGui::SetItemTooltip("Solo %s", filename(animation.resource().blend_state.blend_clip_file_path[i]));
                }
                float gait = animation.gait();
                ImGui::SetNextItemWidth(-1);
                if (ImGui::SliderFloat("##gait", &gait, 0.f, 2.f, "Gait   %.2f", ImGuiSliderFlags_AlwaysClamp))
                    animation.previewGait(gait);
                ImGui::SetItemTooltip("Blend: 0 = idle, 1 = walk, 2 = run. Drag to leave solo mode.");
            }
            else if (layers.size() > 1)
            {
                ImGui::SetNextItemWidth(-1);
                const auto& paths = animation.resource().blend_state.blend_clip_file_path;
                if (ImGui::BeginCombo("##solo", solo < 0 ? "Blend all layers" : filename(paths[solo])))
                {
                    if (ImGui::Selectable("Blend all layers", solo < 0))
                        animation.soloLayer(-1);
                    for (int i = 0; i < static_cast<int>(layers.size()); ++i)
                    {
                        ImGui::PushID(i);
                        if (ImGui::Selectable(filename(paths[i]), solo == i))
                            animation.soloLayer(i);
                        ImGui::PopID();
                    }
                    ImGui::EndCombo();
                }
            }

            int reference = animation.soloLayer();
            if (reference < 0)
                reference = static_cast<int>(std::max_element(layers.begin(), layers.end(), [](const auto& a, const auto& b) {
                    return a.gain < b.gain;
                }) - layers.begin());
            const auto& layer = layers[reference];
            const int last = layer.clip->total_frame - 1;
            const float seconds = animation.resource().blend_state.blend_clip_file_length[reference];
            const int frame = static_cast<int>(std::round(layer.phase * last));
            ImGui::TextDisabled("Frame %d / %d    %.2f / %.2f s", frame + 1, last + 1, layer.phase * seconds, seconds);
            ImGui::SetItemTooltip("Timeline: %s. Scrubbing pauses all layers at the same phase.",
                                  filename(animation.resource().blend_state.blend_clip_file_path[reference]));
            float phase = layer.phase;
            ImGui::SetNextItemWidth(-1);
            if (ImGui::SliderFloat("##timeline", &phase, 0.f, 1.f, "", ImGuiSliderFlags_NoRoundToFormat | ImGuiSliderFlags_NoInput))
            {
                animation.setPaused(true);
                animation.seek(phase);
            }
            if (ImGui::Button(animation.paused() ? "Play" : "Pause", {60, 0}))
                animation.setPaused(!animation.paused());
            for (int direction : {-1, 1})
            {
                ImGui::SameLine();
                ImGui::BeginDisabled(last == 0);
                ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
                if (ImGui::Button(direction < 0 ? "<" : ">", {28, 0}))
                {
                    animation.setPaused(true);
                    animation.seek(float(frame + direction) / last);
                }
                ImGui::PopItemFlag();
                ImGui::SetItemTooltip("%s frame", direction < 0 ? "Previous" : "Next");
                ImGui::EndDisabled();
            }
            if (width > 190.f)
                ImGui::SameLine();
            ImGui::SetNextItemWidth(-1);
            char rate[16];
            std::snprintf(rate, sizeof(rate), "%gx", animation.playbackSpeed());
            if (ImGui::BeginCombo("##speed", rate))
            {
                for (float speed : {-2.f, -1.f, -.5f, .25f, .5f, 1.f, 1.5f, 2.f})
                {
                    std::snprintf(rate, sizeof(rate), "%gx", speed);
                    if (ImGui::Selectable(rate, speed == animation.playbackSpeed()))
                        animation.setPlaybackSpeed(speed);
                }
                ImGui::EndCombo();
            }
        }

        // Keep the serialized arrays in lockstep, including assets with unused trailing entries.
        void resizeLayers(BlendState& state, int index, bool duplicate)
        {
            auto edit = [&](auto& values) {
                values.resize(state.clip_count);
                if (duplicate)
                    values.push_back(values[index]);
                else
                    values.erase(values.begin() + index);
            };
            edit(state.blend_clip_file_path);
            edit(state.blend_clip_file_length);
            edit(state.blend_anim_skel_map_path);
            edit(state.blend_mask_file_path);
            edit(state.blend_weight);
            edit(state.blend_ratio);
            state.clip_count += duplicate ? 1 : -1;
        }
    } // namespace

    void EditorUI::drawAnimation(AnimationComponent& animation)
    {
        if (animation.layers().empty())
        {
            ImGui::TextWrapped("Animation unavailable. Check the skeleton, clips and masks in the log.");
            return;
        }
        drawPlayback(animation);
        const auto& res = animation.resource();
        const auto& state = res.blend_state;
        auto commit = [&](const char* label, unsigned gesture, AnimationEdit edit) {
            std::string error;
            if (!edit.apply(animation, true, error))
            {
                notify(error, true);
                return;
            }
            const auto id = g_editor_global_context.m_scene_manager->getSelectedObjectID();
            m_history.record(m_history.target(id), label, gesture, std::move(edit));
        };
        auto blend = [&](const char* label, BlendState edited, bool locomotion) {
            commit(label, 0, {AnimationEdit::Blend {{state, res.locomotion}, {std::move(edited), locomotion}}});
        };
        ImGui::Spacing();
        ImGui::SeparatorText("Instance settings");
        bool locomotion = animation.locomotionEnabled();
        ImGui::BeginDisabled(state.clip_count != 3);
        if (ImGui::Checkbox("Locomotion", &locomotion))
            blend("Locomotion", state, locomotion);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Requires exactly three layers: idle, walk, run. Walk and run share their phase.");
        float start = res.frame_position;
        ImGui::SetNextItemWidth(-1);
        if (ImGui::SliderFloat("##start", &start, 0.f, 1.f, "Start   %.3f", ImGuiSliderFlags_AlwaysClamp))
            commit("Animation start", ImGui::GetItemID(), {AnimationEdit::Start {res.frame_position, start}});
        ImGui::SetItemTooltip("Saved start position, added to each layer's offset");
        for (int i = 0; i < state.clip_count; ++i)
        {
            ImGui::PushID(i);
            const auto& path = state.blend_clip_file_path[i];
            const char* name = filename(path);
            const auto length = std::string_view(name).find(".animation_clip.json");
            const bool open = ImGui::TreeNodeEx("##slot", ImGuiTreeNodeFlags_SpanAvailWidth,
                                                "%s  /  %.*s", locomotion ? gaitNames[i] : "Layer",
                                                length == std::string_view::npos ? -1 : static_cast<int>(length), name);
            ImGui::SetItemTooltip("Layer %d: %s", i + 1, path.c_str());
            if (open)
            {
                if (ImGui::GetTime() >= m_next_scan)
                {
                    m_files.buildEngineFileTree();
                    m_next_scan = ImGui::GetTime() + 3;
                }
                auto picker = [&](const char* label, const char* type, auto field) {
                    const auto& current = (state.*field)[i];
                    ImGui::TextDisabled("%s", label);
                    ImGui::SetNextItemWidth(-1);
                    ImGui::PushID(label);
                    if (ImGui::BeginCombo("##asset", filename(current)))
                    {
                        for (const auto& file : m_files.getFiles())
                        {
                            if (file->m_file_type != type)
                                continue;
                            const bool selected = current == file->m_file_path;
                            ImGui::PushID(file->m_file_path.c_str());
                            if (ImGui::Selectable(file->m_file_name.c_str(), selected) && !selected)
                            {
                                auto edited = state;
                                (edited.*field)[i] = file->m_file_path;
                                blend(label, std::move(edited), locomotion);
                                ImGui::PopID();
                                break;
                            }
                            if (selected)
                                ImGui::SetItemDefaultFocus();
                            ImGui::SetItemTooltip("%s", file->m_file_path.c_str());
                            ImGui::PopID();
                        }
                        ImGui::EndCombo();
                    }
                    ImGui::PopID();
                };
                picker("Clip", "animation_clip", &BlendState::blend_clip_file_path);
                AnimationEdit::Timing::Values timing {state.blend_clip_file_length[i], state.blend_weight[i], state.blend_ratio[i]};
                auto updateTiming = [&](const char* label) {
                    const AnimationEdit::Timing::Values before {
                        state.blend_clip_file_length[i], state.blend_weight[i], state.blend_ratio[i]};
                    commit(label, ImGui::GetItemID(), {AnimationEdit::Timing {i, before, timing}});
                };
                ImGui::PushItemWidth(-1);
                if (ImGui::DragFloat("##duration", &timing.duration, .01f, .001f, 3600.f, "Duration   %.3f s", ImGuiSliderFlags_AlwaysClamp))
                    updateTiming("Layer duration");
                if (ImGui::DragFloat("##weight", &timing.weight, .01f, 0.f, 100.f, "Weight   %.2f", ImGuiSliderFlags_AlwaysClamp))
                    updateTiming("Layer weight");
                if (!locomotion || i != 2)
                {
                    if (ImGui::SliderFloat("##offset", &timing.offset, 0.f, 1.f, "Offset   %.3f", ImGuiSliderFlags_AlwaysClamp))
                        updateTiming("Layer offset");
                }
                else
                    ImGui::TextDisabled("Offset synced to Walk");
                ImGui::PopItemWidth();
                if (ImGui::TreeNode("Binding"))
                {
                    ImGui::TextWrapped("%s", res.skeleton_file_path.c_str());
                    picker("Channel map", "skeleton_map", &BlendState::blend_anim_skel_map_path);
                    picker("Mask", "skeleton_mask", &BlendState::blend_mask_file_path);
                    ImGui::TreePop();
                }
                if (!locomotion)
                {
                    const bool duplicate = ImGui::Button("Duplicate");
                    ImGui::SameLine();
                    ImGui::BeginDisabled(state.clip_count == 1);
                    const bool remove = ImGui::Button("Remove");
                    ImGui::EndDisabled();
                    if (duplicate || remove)
                    {
                        auto edited = state;
                        resizeLayers(edited, i, duplicate);
                        blend(duplicate ? "Duplicate layer" : "Remove layer", std::move(edited), false);
                        ImGui::TreePop();
                        ImGui::PopID();
                        break;
                    }
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
    }
} // namespace Piccolo
