#include "street_walk_world.h"
#include "runtime/function/controller/character_controller.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include <cmath>
#include <iostream>

using namespace Piccolo;

int main(int argc, char** argv)
{
    if (argc!=2) return 1;
    Narusaka::Tests::StreetWalkWorld world(argv[1]);
    const auto& player=world.player;
    auto* motor=player->getObject().lock()->tryGetComponent(MotorComponent);
    world.tick(1.f/30);
    auto walk=[&](int key, float target, float height) {
        const bool alongX=key==GLFW_KEY_W;
        const float sign=key==GLFW_KEY_D ? -1.f : 1.f;
        auto remaining=[&] {
            const auto p=player->getPosition();
            return sign*(target-(alongX ? p.x : p.y));
        };
        auto step=[&] {
            const float z=player->getPosition().z;
            world.tick(1.f/30);
            if (!motor->isGrounded() || std::abs(player->getPosition().z-z)>.04f)
                throw std::runtime_error("Lost footing on the way to a landmark");
        };
        world.ctx.m_input_system->onKey(key,0,GLFW_PRESS,0);
        for (int i=0; i<1100 && remaining()>.19f; ++i) step();
        world.ctx.m_input_system->onKey(key,0,GLFW_RELEASE,0);
        for (int i=0; i<10; ++i) step();
        const auto p=player->getPosition();
        if (std::abs(remaining())>.12f || std::abs(p.z-height)>.015f)
            throw std::runtime_error("Landmark route blocked at "+std::to_string(p.x)+", "+std::to_string(p.y)+", "+std::to_string(p.z));
    };
    CharacterController capsule(Capsule {},.03f);
    auto checkWall=[&](float distance) {
        const auto p=player->getPosition();
        if (capsule.canTraverse(*world.scene,p,p+Vector3(distance,0,0)))
            throw std::runtime_error("Missing landmark wall");
    };
    walk(GLFW_KEY_D,-.85f,0);
    walk(GLFW_KEY_W,45,0);
    walk(GLFW_KEY_A,32,3.6f);
    checkWall(3.5f);
    walk(GLFW_KEY_D,0,0);
    walk(GLFW_KEY_W,85,0);
    walk(GLFW_KEY_D,-21,-1.65f);
    walk(GLFW_KEY_W,86,-1.65f);
    walk(GLFW_KEY_D,-24,-1.65f);
    checkWall(2.f);
    walk(GLFW_KEY_A,-21,-1.65f);
    std::cout << "Walked from spawn into and out of the shrine and beacon room\n";
}
