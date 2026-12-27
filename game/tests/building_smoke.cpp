#include "test_world.h"
#include "runtime/function/controller/character_controller.h"
#include "runtime/function/story/story_asset.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <set>

using namespace Piccolo;

int main(int argc, char** argv)
{
    if (argc < 2) return 1;
    std::set<int> expected_heights;
    for (int i=2; i<argc; ++i) expected_heights.insert(std::stoi(argv[i]));
    Narusaka::Tests::TestWorld world(argv[1]);
    auto& level = *world.level;
    auto& scene = *world.scene;
    level.tick(.016f);
    Json story, map;
    std::string error;
    if (!loadStoryAsset(level.getStoryUrl(),story,error)) throw std::runtime_error(error);
    if (!world.ctx.m_asset_manager->loadJson(story["minimap"].string_value(),map))
        throw std::runtime_error("Missing map");
    const auto& doors = level.interactions();
    std::set<size_t> entrances;
    for (size_t i=0; i<doors.size(); ++i)
        if (doors.config(i).m_offset.squaredLength()>0)
        {
            const auto& door = doors.config(i);
            const auto inward = door.m_offset.crossProduct(Vector3::UNIT_Z).normalisedCopy();
            level.requestPassage({door.m_center-inward*.8f, inward, &scene});
            entrances.insert(i);
        }
    for (int i=0; i<20; ++i)
    {
        level.tick(1.f/30);
        world.ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc.reset();
    }
    CharacterController walker(Capsule {}, .03f);
    const bool market = entrances.size()==32;
    const auto& buildings = map["buildings"].array_items();
    if (buildings.size()!=(market ? 32 : 14)) throw std::runtime_error("Missing building footprints");
    std::set<int> heights;
    int rooms = 0;
    for (const auto& building : buildings)
    {
        const auto xy = [](const Json& p) { return Vector3(float(p[0].number_value()),float(p[1].number_value()),0); };
        const auto front=xy(building["front"]), right=xy(building["right"]), inward=xy(building["inward"]);
        const auto door = std::find_if(entrances.begin(),entrances.end(),[&](size_t i) {
            return (doors.config(i).m_center-front).length()<1.5f;
        });
        if (door==entrances.end()) throw std::runtime_error("No sliding door at front");
        const auto& config=doors.config(*door);
        entrances.erase(door);
        const int floors=building["floors"].int_value();
        const float storey=building["storey"].number_value(), depth=building["depth"].number_value();
        const float stair=building["stair_x"].number_value(), landing=building["stair_end"].number_value()+.8f;
        const float aisle=market ? -.25f : stair-1.65f;
        const float entry=(config.m_center-front).dotProduct(right);
        if (floors<1 || floors>5 || depth<11 || std::fmod(depth,.25f) || (storey!=3 && storey!=3.25f))
            throw std::runtime_error("Invalid room dimensions");
        heights.insert(floors);
        rooms+=floors;
        const auto at = [&](float x, float y, int floor) { return front+right*x+inward*y+Vector3::UNIT_Z*(floor*storey); };
        // Turn halfway across the front landing, clear of the open door and the guard rail.
        const float turn=(float(building["stair_start"].number_value())+.25f)/2;
        std::vector<Vector3> path {at(entry,-.65f,0), at(entry,turn,0)};
        if (floors==1)
        {
            path.push_back(at(entry,1.65f,0));
            path.push_back(at(aisle,1.65f,0));
            path.push_back(at(aisle,landing,0));
        }
        for (int i=1; i<floors; ++i)
        {
            path.push_back(at(stair,turn,i-1));
            path.push_back(at(stair,landing,i));
            path.push_back(at(aisle,landing,i));
            path.push_back(at(aisle,turn,i));
        }
        // Move the real capsule, without supplying any vertical displacement or teleporting at landings.
        Vector3 p=path.front();
        const auto walk = [&](Vector3 target) {
            const auto fail = [&](const char* why) {
                const auto local=p-front;
                throw std::runtime_error(config.m_target+": "+why+" at "+std::to_string(local.dotProduct(right))+", "+
                                         std::to_string(local.dotProduct(inward))+", "+std::to_string(p.z));
            };
            for (int step=0; step<300; ++step)
            {
                auto delta=target-p;
                delta.z=0;
                const float distance=delta.length();
                if (distance<.001f)
                {
                    if (std::abs(p.z-target.z)>.015f) fail("wrong floor");
                    return;
                }
                const float stride=std::min(.075f,distance);
                const auto last=p;
                p=walker.move(p,delta*(stride/distance));
                const float descent=CharacterController::maxGrade*stride;
                if (!walker.snapToGround(scene,p,descent) || std::abs(p.z-last.z)>descent+.031f) fail("lost footing");
                if ((p-last).length()<.0001f) fail("blocked");
            }
            fail("did not reach landing");
        };
        for (const auto& point : path) walk(point);
        for (auto it=path.rbegin(); it!=path.rend(); ++it) walk(*it);
    }
    if (!entrances.empty()) throw std::runtime_error("Unmatched entrance");
    if (!expected_heights.empty() && heights!=expected_heights) throw std::runtime_error("Unexpected building heights");
    std::cout << buildings.size() << " entrances, " << rooms << " floors, all stairs traversed both ways\n";
}
