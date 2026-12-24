#include "runtime/function/story/story.h"

#include <stdexcept>

using namespace Piccolo;

namespace
{
    void check(bool ok, const std::string& message)
    {
        if (!ok)
            throw std::runtime_error(message);
    }

    Json parse(const std::string& source)
    {
        std::string error;
        Json value = Json::parse(source, error);
        check(error.empty(), error);
        return value;
    }

    StoryRuntime load(const std::string& source)
    {
        StoryRuntime story;
        std::string error;
        check(story.load(parse(source), error), error);
        return story;
    }

    void calendar()
    {
        auto story = load(R"({"initial":"s","states":{"s":{}},
                              "clock":{"start":"1999-12-31 23:59","seconds_per_minute":2}})");
        const auto revision = story.revision();
        story.tick(1.5f);
        const Json saved = parse(story.snapshot().dump());
        story.tick(.5f);
        check(story.dateTime() == "2000-01-01 00:00" && revision == story.revision(), "idle midnight");
        check(story.advance(59 * 1440) && story.dateTime() == "2000-02-29 00:00", "400 year leap rule");
        check(!story.advance(-1) && story.advance(1440) && story.dateTime() == "2000-03-01 00:00", "forward only");
        std::string error;
        check(story.restore(saved, error), error);
        story.tick(.5f);
        check(story.dateTime() == "2000-01-01 00:00", "fractional clock lost on restore");

        auto fast = load(R"({"initial":"s","states":{"s":{}},"clock":{"seconds_per_minute":0.1}})");
        fast.tick(1.f);
        fast.tick(.01f);
        check(fast.dateTime() == "1996-04-06 15:40", "decimal clock counted a minute twice");
        auto century = load(R"({"initial":"s","states":{"s":{}},"clock":{"start":"2100-02-28 23:59"}})");
        century.tick(100);
        check(century.advance(1) && century.dateTime() == "2100-03-01 00:00", "manual non-leap century");
        auto limit = load(R"({"initial":"s","states":{"s":{}},"clock":{"start":"9999-12-31 23:59"}})");
        check(!limit.advance(1) && limit.dateTime() == "9999-12-31 23:59", "calendar must not wrap");
    }

    void conversation()
    {
        auto story = load(R"({
          "initial":"meet", "residents":{"A":{},"B":{}}, "clock":{"seconds_per_minute":1},
          "quests":{"find":"寻物"},"items":{"coin":"硬币"},"clues":{"note":"便条"},
          "states":{
            "meet":{"effects":{"items":{"coin":2},"quests":{"find":"active"},"clues":["note"]},
              "A":{"text":"去吗？","effects":{"items":{"coin":-1}},"choices":[
                {"text":"太贵","effects":{"items":{"coin":-1}},"next":"shop"},
                {"text":"已有","when":{"flags":{"met":true}},"next":"shop"},
                {"text":"走","when":{"flags":{"met":false},"items":{"coin":2},"clues":["note"],"quests":{"find":"active"}},
                 "effects":{"flags":{"met":true},"minutes":5},"next":"shop","continue_with":"B"}]}},
            "shop":{"effects":{"items":{"coin":-1}},"events":{"door":"end"},
              "B":{"text":"到了","next":"wait","effects":{"quests":{"find":"completed"}}}},
            "wait":{"events":{"door":"end"},"B":{"text":"还要吗？","effects":{"flags":{"bad":true}},
                     "choices":[{"text":"买","effects":{"items":{"coin":-1}}},{"text":"找","when":{"quests":{"find":"active"}}}]}},
            "end":{"B":{"text":"谢谢","choices":[{"text":"收下","effects":{"items":{"coin":1}}}]}}}
        })");
        check(!story.canTalk("B") && !story.talk("unknown") && story.talk("A"), "start conversation");
        const auto before = story.snapshot();
        const auto rev = story.revision();
        story.tick(300);
        check(!story.choose(-1) && !story.choose(0) && !story.choose(1) && !story.choose(3) &&
              story.revision() == rev && before == story.snapshot(), "guard or combined costs partially applied");
        check(story.available(2) && story.choose(2) && story.state() == "shop" && story.speaker() == "B" &&
              story.items().empty() && story.flags().at("met").bool_value() && story.hasClue("note") &&
              story.dateTime() == "1996-04-06 15:35", "choice and follow-up");
        check(!story.inspect("door") && story.choose(-1) && story.quests().at("find").string_value() == "completed",
              "continue line and complete quest");
        check(story.talk("B") && story.available(-1) && story.choose(-1) && story.speaker().empty() &&
              !story.flags().count("bad"), "all hidden choices must allow dismissal without reward");
        check(!story.inspect("wrong") && story.inspect("door") && story.state() == "end", "state-local event");
        check(story.talk("B") && story.choose(0) && story.items().at("coin").int_value() == 1, "effects only");
        check(story.talk("A") && story.dialogue()["text"].string_value() == "去吗？" && story.choose(-1) &&
              story.state() == "end" && story.items().at("coin").int_value() == 1, "fallback replayed action");
        std::string error;
        check(story.restore(parse(before.dump()), error) && story.snapshot() == before && story.available(2),
              "restore an open dialogue without applying entry effects twice");
    }

    void schedules()
    {
        auto story = load(R"({
          "initial":"a","states":{"a":{},"b":{"effects":{"items":{"bell":1}}}},
          "clock":{"start":"1996-02-28 23:59"},"items":{"bell":"铃"},
          "schedules":[
            {"id":"morning","at":"1996-02-29 07:00","when":{"flags":{"awake":true}},"next":"b"},
            {"id":"dawn","at":"00:00","effects":{"items":{"bell":1}}},
            {"id":"once","at":"1996-02-29 00:00","when":{"items":{"bell":1}},"effects":{"flags":{"awake":true}}},
            {"id":"miss","at":"1996-02-28 23:59","when":{"flags":{"awake":true}},"effects":{"flags":{"bad":true}}},
            {"id":"start","at":"23:59","effects":{"flags":{"started":true}}}
          ]})");
        check(story.flags().count("started") && story.advance(1) && story.flags().count("awake"), "inclusive start and ties");
        const auto saved = story.snapshot();
        const auto revision = story.revision();
        check(story.advance(2 * 1440) && story.state() == "b" && story.items().at("bell").int_value() == 4 &&
              story.dateTime() == "1996-03-02 00:00" && !story.flags().count("bad") && story.revision() > revision,
              "merge one-shot and daily events across days");
        const auto end = story.snapshot();
        std::string error;
        check(story.restore(saved, error) && story.advance(2 * 1440) && story.snapshot() == end,
              "restore must not replay events at the save minute");
    }

    void validationAndRollback()
    {
        auto story = load(R"({"initial":"s","states":{"s":{"A":{"text":"好"}}},"residents":{"A":{}}})");
        check(story.talk("A"), "open dialogue");
        const auto before = story.snapshot();
        const auto rev = story.revision();
        const auto invalid = parse(R"({
          "clock":{"start":"1900-02-29 00:00"},"initial":"a","residents":{"A":{}},
          "states":{"a":{"effects":{"minutes":1440},"events":{"door":"missing"},
            "A":{"text":"问","choices":[{"text":"答","when":{"items":{"ghost":1}},"continue_with":"missing"}]}}},
          "schedules":[{"id":"loop","at":"12:00","next":"a"},
                       {"id":"loop","at":"25:00","effects":{"minutes":1}}]})");
        std::string messages;
        for (const auto& issue : StoryRuntime::validate(invalid))
            messages += issue + '\n';
        for (const auto* path : {"clock.start", "events.door", "choices[0].when.items.ghost", "continue_with",
                                 "schedules[0].next", "schedules[1].id", "schedules[1].effects.minutes", "schedules[1].at"})
            check(messages.find(path) != std::string::npos, std::string("missing validation location: ") + path);
        std::string error;
        check(!story.load(invalid, error) && !error.empty() && story.snapshot() == before && story.revision() == rev,
              "failed reload must preserve live dialogue");
        for (const auto& [field, bad] : Json::object {{"state", "deleted"}, {"speaker", "B"}, {"elapsed", 1},
                 {"time", "1996-02-30 00:00"}, {"flags", Json::object {{"flag", 1}}}, {"clues", Json::array {"unknown"}},
                 {"items", Json::object {{"coin", -1}}}, {"quests", Json::object {{"x", "oops"}}}})
        {
            auto broken = before.object_items();
            broken[field] = bad;
            check(!story.restore(broken, error) && !error.empty() && story.snapshot() == before && story.revision() == rev,
                  "bad save mutated live story: " + field);
        }
    }
} // namespace

int main()
{
    calendar();
    conversation();
    schedules();
    validationAndRollback();
}
