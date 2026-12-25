#include "audio_fixture.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/config_manager/config_manager.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/platform/file_service/file_service.h"

#include <array>
#include <chrono>
#include <stdexcept>

using namespace Piccolo;
namespace fs = std::filesystem;

static void check(bool ok, const char* message)
{
    if (!ok)
        throw std::runtime_error(message);
}

// Discard the first half of the block to let the mixer's gain ramp settle.
static std::array<float, 2> levels(AudioSystem& audio)
{
    std::array<float, 2048> samples {};
    check(audio.mix(samples.data(), 1024), "Offline mix failed");
    std::array<float, 2> sum {};
    for (size_t i = samples.size() / 2; i < samples.size(); ++i)
        sum[i % 2] += std::abs(samples[i]);
    return sum;
}

int main()
{
    const auto root = fs::temp_directory_path() /
                      ("piccolo-audio-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(root), "Failed to create audio fixture directory");
    writeTone(root / "tone.wav");
    std::ofstream(root / "broken.wav") << "invalid audio";
    std::ofstream(root / "audio.ini") << "BinaryRootFolder=.\nAssetFolder=.\n";
    auto& config = g_runtime_global_context.m_config_manager;
    config = std::make_shared<ConfigManager>();
    config->initialize(root / "audio.ini");

    AudioSystem audio(AudioSystem::Output::Offline);
    audio.setListener({4, 0, 0}, Vector3::UNIT_Y);
    audio.tick();
    check(levels(audio) == std::array<float, 2>{} && !audio.play("missing.wav") &&
              !audio.play(std::string("tone.wav\0", 9)) && !audio.isInitialized(),
          "Invalid files or an idle mix opened the backend");
    check(!audio.play("broken.wav") && !audio.soundCount(), "Invalid audio left a live voice");
    const auto loop = audio.play("tone.wav", true);
    check(loop && audio.isPlaying(loop), "Cannot start loop");
    const float full = levels(audio)[0];
    check(full > 1.f, "Audio output is silent");
    audio.setVolume(loop, 0.25f);
    const float quiet = levels(audio)[0];
    check(quiet > full * .18f && quiet < full * .32f, "Gain did not scale PCM samples");
    audio.setVolume(loop, 1.f);
    audio.setPosition(loop, {5, 0, 0});
    const auto right = levels(audio);
    check(right[1] > right[0] && audio.isPlaying(loop), "Loop or rightward pan failed");
    audio.setListener({6, 0, 0}, Vector3::UNIT_Y);
    const auto left = levels(audio);
    check(left[0] > left[1], "Listener movement did not reverse pan");
    audio.setListener({6, 0, 0}, Vector3::NEGATIVE_UNIT_Y);
    const auto turned = levels(audio);
    check(turned[1] > turned[0], "Listener rotation did not reverse pan");
    audio.setPosition(loop, {6,-1.5f,0});
    const auto front = levels(audio);
    audio.setPosition(loop, {6,1.5f,0});
    const auto rear = levels(audio);
    check(rear[0] < front[0]*.8f && rear[0] > 0.f, "Rear source has no directional falloff");
    audio.setPosition(loop, {6,-3,0});
    const auto middle = levels(audio);
    audio.setPosition(loop, {6,-12,0});
    const auto far = levels(audio);
    if (!(front[0] > 2*middle[0] && middle[0] > 6*far[0] && far[0] > 0.f))
        throw std::runtime_error("Unexpected 1.5/3/12 m levels: " + std::to_string(front[0]) + "/" +
                                 std::to_string(middle[0]) + "/" + std::to_string(far[0]));
    audio.stop(loop);
    check(!audio.isPlaying(loop) && levels(audio) == std::array<float, 2>{}, "Stopped sound remained audible");

    const auto once = audio.play((root / "tone.wav").u8string());
    const auto other = audio.play("tone.wav", true, 0.5f, Vector3 {6, 1, 0});
    check(once && other && once != other && audio.soundCount() == 2, "Overlapping sounds shared a handle");
    for (int i = 0; i < 4; ++i)
        levels(audio);
    audio.tick();
    check(!audio.isPlaying(once) && audio.isPlaying(other) && audio.soundCount() == 1,
          "Finished voice was not collected independently");
    audio.stopAll();
    check(!audio.soundCount() && levels(audio) == std::array<float, 2>{}, "stopAll left audible voices");
    audio.clear();
    check(!audio.isInitialized(), "Audio backend was not released");
    const auto restarted = audio.play("tone.wav");
    audio.stop(loop);
    check(restarted && levels(audio)[0] > 1.f, "Audio restart failed or an old handle was reused");
    for (int i = 0; i < 3; ++i)
        levels(audio);
    audio.tick();
    check(!audio.soundCount(), "Last one-shot did not terminate");
    audio.clear();
    auto& ctx = g_runtime_global_context;
    ctx.m_file_system = std::make_shared<FileSystem>();
    ctx.m_asset_manager = std::make_shared<AssetManager>();
    ctx.m_asset_manager->refreshRegistry();
    const auto* tone = ctx.m_asset_manager->registry().find("tone.wav");
    check(tone, "Audio asset not indexed");
    const std::string reference = "asset://" + tone->id;
    fs::rename(root / "tone.wav", root / "renamed.wav");
    ctx.m_asset_manager->refreshRegistry();
    check(!audio.play("asset://unknown") && audio.play(reference) && levels(audio)[0] > 1.f,
          "Stable audio reference was lost on rename");
    audio.clear();
    ctx.shutdownSystems();
    fs::remove_all(root);
}
