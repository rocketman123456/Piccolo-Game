-- MIDI A0 through C8. Skip the previous key without rerolling.
local first, last = 21, 108
local previous

function on_interact()
    local key = math.random(first, previous and last - 1 or last)
    if previous and key >= previous then key = key + 1 end
    if play_clip("asset/audio/piano/" .. key .. ".flac") then
        previous = key
    end
end
