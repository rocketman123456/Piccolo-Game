#include "launcher.h"
#include "management_feature.h"

int main(int argc, char** argv)
{
    bool night = false, market = false, street = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--night") night = true;
        if (arg == "--market") market = true;
        if (arg == "--street") street = true;
    }
    auto config = std::filesystem::absolute(argv[0]).replace_extension(".ini");
    if (market) config.replace_filename(night ? "NarusakaMarketNight.ini" : "NarusakaMarket.ini");
    else if (night) config.replace_filename("NarusakaNight.ini");
    else if (street) config.replace_filename("NarusakaStreet.ini");
    std::string window = market ? "Narusaka  /  Market" : (street || night) ? "Narusaka" : "Narusaka  /  Kitayama  0.0.1";
    if (night) window += "  /  Night";
    return Narusaka::runGame({config, window, street || night || market ? nullptr : "title.kitayama", "Narusaka",
                              Narusaka::registerManagementFeature});
}
