#pragma once

#include "runtime/core/meta/json.h"
#include "runtime/function/ui/game_canvas.h"
#include <filesystem>
#include <functional>
#include <memory>

namespace Piccolo
{
    struct UIRect
    {
        Vector2 pos, size;
        bool contains(Vector2 p) const
        {
            return p.x >= pos.x && p.y >= pos.y && p.x < pos.x + size.x && p.y < pos.y + size.y;
        }
    };

    struct UIStats
    {
        int nodes {}, visible {}, bound {}, measured {}, placed {}, textMeasures {}, drawCalls {};
        double cpuMs {};
    };

    struct UIDragEvent
    {
        std::string source, target;
        int sourceIndex {}, targetIndex {};
        Vector2 mousePosition;
        Json payload;
    };

    // One retained tree per screen. Coordinates returned by rect/hit are absolute logical pixels.
    class UIDocument
    {
    public:
        using Event = std::function<void(int)>;
        using Paint = std::function<void(GameCanvas&, UIRect)>;
        UIDocument();
        ~UIDocument();
        UIDocument(const UIDocument&);
        UIDocument& operator=(const UIDocument&);
        UIDocument(UIDocument&&) noexcept;
        UIDocument& operator=(UIDocument&&) noexcept;

        // Both operations are transactional. Only load watches the source and its dependencies.
        bool load(const std::filesystem::path& file);
        bool build(const Json& root, const std::filesystem::path& file);
        const std::string& error() const;
        void set(const std::string& key, const Json& value);
        const Json& get(const std::string& key) const;
        void on(const std::string& event, Event callback);
        void onDrop(const std::string& event, std::function<void(const UIDragEvent&)> callback);
        void focus(const std::string& id);
        std::string focused() const;
        const UIStats& stats() const;
        Json inspect(const std::string& id) const;
        void seek(float seconds);
        void custom(const std::string& id, Paint callback);
        void draw(Vector2 origin, Vector2 size, bool interactive = true, float scale = 1);
        UIRect rect(const std::string& id) const;
        std::string hit(Vector2 point) const;
        void play(const std::string& animation);
        void show();
        void hide();
        bool visible() const;
        float scroll(const std::string& id) const;
        void scrollTo(const std::string& id, float pixels);
        void reveal(const std::string& id);

    private:
        friend class UIManager;
        struct State;
        std::unique_ptr<State> m;
        bool replace(const Json* root, const std::filesystem::path& file);
    };
}
