#include "runtime/function/story/story.h"
#include <stdexcept>
using namespace Piccolo;

static void check(bool value, const std::string& reason)
{
    if (!value) throw std::runtime_error(reason);
}

static void encounters()
{
    std::string error;
    auto data = Json::parse(R"({
      "initial":"start","clock":{"start":"1996-04-06 21:59"},
      "residents":{"A":{"routine":[
        {"id":"night","start":"22:00","end":"02:00","date":"1996-04-06","behavior":"stay",
         "dialogue":{"text":"普通","choices":[{"text":"问路","effects":{"flags":{"asked":true}}}]},
         "special":{"from":"start","when":{"flags":{"asked":true}},"text":"特别","next":"event"}},
        {"id":"sleep","start":"02:00","end":"06:00","silent":true,"behavior":"home"}]},
        "B":{"routine":[{"id":"late","start":"00:00","end":"00:00","behavior":"stay",
         "dialogue":{"text":"接话","continue_with":"A"}}]}},
      "states":{"start":{"A":{"text":"原剧情"}},"event":{"timeline":"scene"}},
      "timelines":{"scene":{"duration":2,"cues":[{"at":1,"type":"dialogue","text":"再见"}]}}
    })",error);
    StoryRuntime story;
    check(story.load(data,error),error);
    check(story.talk("A") && story.dialogue()["text"]=="原剧情" && story.choose(-1),"Before shift");
    check(story.advance(1) && story.talk("A") && story.dialogue()["text"]=="普通", "Inclusive shift start");
    check(!story.advance(240) && story.choose(0) && story.advance(180), "Scheduled option or paused clock");
    const auto before = story.snapshot();
    check(story.interactionAt("A","1996-04-07 01:59").source == StoryRuntime::Interaction::Special &&
          story.interactionAt("A","1996-04-07 02:00").speech.is_null() && story.snapshot()==before,
          "Interaction preview mutated time or missed midnight");
    check(story.talk("B") && story.choose(-1) && story.speaker()=="A" && story.dialogue()["text"]=="原剧情",
          "Scheduled encounter intercepted a scripted continuation");
    story.closeDialogue();
    check(story.talk("A") && story.dialogue()["text"]=="特别" && story.state()=="start", "Special not gated");
    const auto saved = story.snapshot();
    story.closeDialogue();
    check(story.advance(60) && !story.canTalk("A") && !story.talk("A"),"Silent shift ignored");
    const auto asleep = story.snapshot();
    auto bad = saved.object_items();
    bad["time"] = "1996-04-07 02:00";
    check(!story.restore(bad,error) && story.snapshot()==asleep,"Loaded a dialogue outside its shift");
    check(story.restore(saved,error) && story.dialogue()["text"]=="特别" && story.choose(-1) &&
          story.state()=="event" && story.timeline().active(), "Lost encounter on restore");
    story.skipTimeline();
    check(story.talk("A") && story.dialogue()["text"]=="普通", "Special replayed in wrong state");
    auto invalid = Json::parse(R"({"initial":"s","states":{"s":{}},"residents":{"A":{"routine":[
      {"id":"r","start":"01:00","end":"12:00","behavior":"stay","place":7,"silent":true,
       "dialogue":{"text":"","choices":[{"text":"x","next":"lost"}]},
       "special":{"from":"bad","text":"","when":{"items":{"missing":1}}}}]}}})",error);
    std::string errors;
    for (const auto& issue : StoryRuntime::validate(invalid)) errors += issue;
    for (const auto* field : {".place", ".silent", ".dialogue.text", ".choices[0].next", ".special.next",
                              ".special.from", ".special.text", ".special.when.items.missing"})
        check(errors.find(field)!=std::string::npos, std::string("Missing diagnostic: ")+field);
}

int main()
{
    encounters();
    std::string error;
    auto data = Json::parse(R"({
      "clock":{"start":"1996-04-06 21:59","seconds_per_minute":1},
      "residents":{"A":{"routine":[
        {"id":"meeting","start":"00:00","end":"00:00","behavior":"stay","when":{"flags":{"busy":true}}},
        {"id":"night","start":"22:00","end":"02:00","weekdays":[6],"behavior":"patrol","points":[{"x":1,"y":0},{"x":2,"y":0}]},
        {"id":"exception","start":"01:00","end":"03:00","date":"1996-04-07","behavior":"home"}]}},
      "initial":"a","states":{"a":{"events":{"door":"b"}},"b":{"effects":{"flags":{"busy":true}},"timeline":"meeting"}},
      "timelines":{"meeting":{"duration":3,"cues":[{"at":0.5,"type":"dialogue","text":"等一下"}]}}
    })",error);
    StoryRuntime story;
    check(story.load(data,error),error);
    check(story.routine("A").is_null(),"shift started early");
    story.tick(1);
    check(story.routine("A")["id"]=="night", "Saturday shift missing");
    check(story.routineAt("A","1996-04-07 01:59")["id"]=="night", "cross-midnight priority");
    check(story.routineAt("A","1996-04-07 02:00")["id"]=="exception", "exclusive end");
    check(story.routineAt("A","1996-04-08 01:30").is_null() && story.routineAt("A","invalid").is_null(),"date leak");
    story.progress("A") = {"night",1,.4f};
    const auto before=story.snapshot();
    check(story.inspect("door") && story.timeline().active() && story.routine("A")["id"]=="meeting", "condition override");
    story.tick(1);
    check(!story.advance(1) && story.dateTime()=="1996-04-06 22:00" && story.timeline().dialogue().is_object(),"clock during dialogue");
    auto saved = story.snapshot();
    story.skipTimeline();
    check(story.restore(saved,error) && story.timeline().dialogue().is_object(),"resume line");
    story.confirmTimeline();
    story.tick(3);
    check(!story.timeline().active() && story.restore(before,error) && story.progress("A").nextPoint==1 &&
          story.progress("A").wait==.4f && story.routine("A")["id"]=="night", "lost patrol cursor");
    auto broken = before.object_items();
    broken["routines"] = Json::object {{"A",Json::object {{"id","night"},{"next_point",2},{"wait_seconds",0}}}};
    check(!story.restore(broken,error) && story.snapshot()==before,"out-of-bounds cursor accepted");
    broken.erase("routines");
    check(story.restore(broken,error) && story.progress("A").id.empty(), "legacy save did not reset route");
    auto replacement = Json::parse(R"({"initial":"a","states":{"a":{}},"residents":{"A":{"routine":[
      {"id":"first","start":"22:00","end":"02:00","date":"0001-01-01","behavior":"home"},
      {"id":"weekend","start":"08:00","end":"08:00","weekdays":[6,7],"behavior":"stay"}]}}})",error);
    check(story.load(replacement,error),error);
    check(story.routineAt("A","0001-01-01 01:00").is_null() &&
          story.routineAt("A","0001-01-02 01:00")["id"]=="first", "first calendar date overnight");
    check(story.routineAt("A","1996-04-08 07:59")["id"]=="weekend" &&
          story.routineAt("A","1996-04-08 08:00").is_null(), "Sunday full-day shift boundary");
    const auto manualTime = story.dateTime();
    story.tick(10);
    check(story.dateTime()==manualTime, "reload retained automatic clock");
    auto invalid = Json::parse(R"({"initial":"a","states":{"a":{"timeline":"unknown"}},"residents":{"A":{"routine":[
      {"id":"x","start":"27:00","end":"01:00","weekdays":[1,1],"behavior":"patrol","points":[]},
      {"id":"x","start":"09:00","end":"11:00","date":"1996-02-30","behavior":"goto","speed":-1}]}}})",error);
    std::string issues;
    for (const auto& issue : StoryRuntime::validate(invalid)) issues += issue;
    for (auto key : {".timeline", ".start", ".weekdays", ".points", ".date", "[1].id", ".speed"})
        check(issues.find(key)!=std::string::npos, std::string("Missing field diagnostic ")+key);
}
