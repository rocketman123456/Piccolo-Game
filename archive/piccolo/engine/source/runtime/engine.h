#pragma once

#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <string>
#include <unordered_set>

namespace Piccolo
{
    extern bool                            g_is_editor_mode;
    extern std::unordered_set<std::string> g_editor_tick_component_types;

    class PiccoloEngine
    {
        friend class PiccoloEditor;

        static const float s_fps_alpha;

    public:
        // Hidden mode still creates a window and render device, but mixes audio offline.
        void startEngine(const std::string& config_file_path, bool hidden = false);
        void shutdownEngine();

        void initialize();
        void clear();

        bool isQuit() const { return m_is_quit; }
        void run();
        // Hosts with their own event loop pass seconds and stop when this returns false.
        bool tickOneFrame(float delta_time);

        // After default world loading, before interactions and component scripts.
        void setBeforeLevelTick(std::function<void()> callback) { m_before_level_tick = std::move(callback); }
        // Runs before debug drawing and render submission. The callback may replace the active level.
        void setAfterWorldTick(std::function<void(float)> callback) { m_after_world_tick = std::move(callback); }
        int getFPS() const { return m_fps; }

    protected:
        void logicalTick(float delta_time);
        bool rendererTick(float delta_time);

        void calculateFPS(float delta_time);

        // Sampling advances the clock; share the result across all stages of the frame.
        float calculateDeltaTime();

    protected:
        std::function<void()> m_before_level_tick;
        std::function<void(float)> m_after_world_tick;
        bool m_is_quit {false};

        std::chrono::steady_clock::time_point m_last_tick_time_point {std::chrono::steady_clock::now()};

        float m_average_duration {0.f};
        int   m_frame_count {0};
        int   m_fps {0};
    };

} // namespace Piccolo
