#include "runtime/function/story/timeline.h"

#include <cmath>
#include <stdexcept>

using namespace Piccolo;

namespace
{
    void check(bool ok, const std::string& message)
    {
        if (!ok)
            throw std::runtime_error(message);
    }

    Json parse(const std::string& text)
    {
        std::string error;
        Json result = Json::parse(text, error);
        check(error.empty(), error);
        return result;
    }

    const Json scene = parse(R"({"duration":3,"cues":[
        {"at":2,"type":"move","actor":"li","to":[3,4,5],"duration":1},
        {"at":0,"type":"camera","eye":[0,1,2],"target":[1,2,3]},
        {"at":0,"type":"move","actor":"li","to":[1,2,3],"duration":1},
        {"at":0,"type":"action","actor":"li","layer":4,"duration":1},
        {"at":0,"type":"sound","clip":"bell"},
        {"at":0,"type":"fade","duration":2,"opacity":1},
        {"at":0,"type":"camera","eye":[4,3,2],"target":[1,2,5],"duration":2,"fov":80},
        {"at":1,"type":"sound","clip":"door"},
        {"at":1,"type":"dialogue","speaker":"li","text":"到了。"},
        {"at":1,"type":"sound","clip":"keys","actor":"$player","volume":0.4},
        {"at":1,"type":"dialogue","text":"门开了。"},
        {"at":1,"type":"move","actor":"li","to":[2,3,4],"duration":1},
        {"at":2,"type":"fade","duration":0,"opacity":0},
        {"at":3,"type":"dialogue","text":"再见。"},
        {"at":3,"type":"sound","clip":"end"}
    ]})");

    StoryTimeline resume(const StoryTimeline& original)
    {
        StoryTimeline copy;
        std::string error;
        check(copy.restore(scene, parse(original.snapshot().dump()), error), error);
        check(copy.sounds().empty(), "restore emitted sound");
        return copy;
    }

    void playback()
    {
        StoryTimeline player;
        std::string error;
        check(player.start(scene, error), error);
        player = resume(player);
        check(player.active() && player.camera().is_null() && player.move("li").is_null(), "premature cues");
        player.tick(0);
        check(player.sounds().size() == 1 && player.sounds()[0]["clip"] == "bell", "armed at zero");
        check(player.action("li")["layer"] == 4 && player.previousMove("li").is_null(), "first pose");
        check(player.camera()["fov"] == 60 && player.camera()["eye"][0] == 0, "initial cut");
        player.tick(0);
        check(player.sounds().empty(), "repeated zero tick");
        player.tick(9);
        check(player.time() == 1 && player.dialogue()["speaker"] == "li", "overshot dialogue");
        check(player.sounds().size() == 1 && player.sounds()[0]["clip"] == "door", "same-time order");
        check(player.opacity() == 0.5f && player.camera()["fov"] == 70 && player.camera()["eye"][0] == 2 &&
                  player.camera()["target"][2] == 4, "midpoint interpolation");
        check(player.action("li").is_null() && player.move("li")["to"][0] == 1, "action expiration");
        player = resume(player);
        player.tick(8);
        check(player.time() == 1 && player.dialogue()["text"] == "到了。" && player.sounds().empty(), "paused save");
        player.confirm();
        player = resume(player);
        player.tick(0);
        check(player.dialogue()["text"] == "门开了。" && player.sounds().size() == 1 &&
                  player.sounds()[0]["clip"] == "keys", "confirmed save lost remaining cues");
        player = resume(player);
        player.confirm();
        player.tick(0);
        check(player.move("li")["to"][0] == 2 && player.previousMove("li")["to"][0] == 1, "second pose");
        player.tick(1);
        check(player.move("li")["to"][0] == 3 && player.previousMove("li")["to"][0] == 2, "third pose");
        check(player.opacity() == 0 && player.camera()["fov"] == 80, "last visual keyframes");
        player.tick(1);
        player = resume(player);
        check(player.active() && player.dialogue()["text"] == "再见。", "end dialogue");
        player.confirm();
        player.tick(0);
        check(!player.active() && player.sounds().size() == 1 && player.sounds()[0]["clip"] == "end", "final cue");
        player = resume(player);
        player.tick(1);
        check(!player.active() && player.time() == 3 && player.sounds().empty(), "finished save");
    }

    void skipAndRollback()
    {
        StoryTimeline player;
        std::string error;
        check(player.start(scene, error), error);
        player.tick(1);
        check(!player.restore(scene, parse(R"({"time":1,"armed":false,"dialogue":0})"), error), "invalid cursor");
        check(!player.start(Json(), error) && player.dialogue()["speaker"] == "li", "failed load changed playback");
        player.skip();
        check(!player.active() && player.dialogue().is_null() && player.sounds().empty(), "skip dispatched events");
        check(player.time() == 3 && player.move("li")["to"][0] == 3 && player.previousMove("li")["to"][0] == 2 &&
                  player.camera()["eye"][0] == 4 && player.opacity() == 0, "skip lost final pose");
        check(player.start(parse(R"({"duration":0.3,"cues":[
            {"type":"action","at":0.1,"duration":0.2,"actor":"li","layer":1},
            {"type":"dialogue","at":0.3,"text":"结束"}]})"), error), error);
        player.tick(0.1f);
        player.tick(0.2f);
        check(player.action("li").is_null() && !player.dialogue().is_null(), "fractional endpoint");
        player.confirm();
        check(!player.active(), "last dialogue did not finish");
    }

    void validation()
    {
        const auto valid = [](const Json& timeline) {
            return StoryTimeline::validate(Json::object {{"residents", Json::object {{"li", Json::object {}}}},
                                                          {"timelines", Json::object {{"scene", timeline}}}}).empty();
        };
        check(valid(scene), "unsorted adjacent moves or parallel action rejected");
        for (const auto& cues : {
                 R"({"at":0,"type":"sound","actor":"unknown","clip":"bell"})",
                 R"({"at":0,"type":"dialogue","speaker":"unknown","text":"哦"})",
                 R"({"at":0,"type":"move","actor":"li","duration":1,"to":[1,2]})",
                 R"({"at":1,"type":"action","actor":"li","duration":1,"layer":0},{"at":0,"type":"action","actor":"li","duration":2,"layer":1})",
                 R"({"at":1,"type":"fade","duration":2,"opacity":1})",
                 R"({"at":-1,"type":"dialogue","text":"哦"})",
                 R"({"at":0,"type":"camera","eye":[1,2,3],"target":[1,2,3]})",
                 R"({"at":0,"type":"unsupported"})"})
            check(!valid(parse(std::string(R"({"duration":2,"cues":[)") + cues + "]}")), cues);
    }
} // namespace

int main()
{
    validation();
    playback();
    skipAndRollback();
}
