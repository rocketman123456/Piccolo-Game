#include "story_session.h"
#include "test_world.h"

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    Narusaka::Tests::TestWorld world(argv[1]);
    for (int branch : {0, 1})
    {
        Narusaka::StorySession session(*world.level, world.level->getStoryUrl(), {});
        auto& demo = session.demo();
        if (!demo.error().empty()) throw std::runtime_error(demo.error());
        auto& story = demo.story();
        auto talk = [&](const char* who, int choice = -1) {
            if (!story.talk(who) || !story.choose(choice)) throw std::runtime_error(who);
        };
        if (story.inspect("piano_main") || story.hasClue("key")) return 2;
        talk("Nao", branch);
        if (branch) talk("Nao");
        if (!story.hasClue("rumor") || !story.inspect("piano_main") || !story.hasClue("key")) return 3;
        talk("Nao", branch);
        talk(branch ? "Aki" : "Gen");
        if (story.hasClue("return") || story.hasClue("lamp") != (branch == 0) || story.hasClue("runner") != (branch == 1)) return 4;
        talk("Nao");
        if (story.state() != "home" || !story.hasClue("return")) return 5;
    }
}
