-- Each actor has its own Lua state. Alternate takes on each side without a timer.
local samples = {
    left = {"asset/audio/footsteps/Fantozzi-StoneL1.flac", "asset/audio/footsteps/Fantozzi-StoneL2.flac",
            "asset/audio/footsteps/Fantozzi-StoneL3.flac"},
    right = {"asset/audio/footsteps/Fantozzi-StoneR1.flac", "asset/audio/footsteps/Fantozzi-StoneR2.flac",
             "asset/audio/footsteps/Fantozzi-StoneR3.flac"}
}
local previous = {}

function on_footstep(side, gait, landed)
    local take = landed and 3 or (gait >= 1.5 and 2 or 1)
    if previous[side] == take then take = take % 3 + 1 end
    if play_clip(samples[side][take]) then previous[side] = take end
end
