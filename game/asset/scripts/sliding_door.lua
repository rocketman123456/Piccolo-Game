-- The shop requests a new state. Collision and automatic closing stay with the door.
function on_interact(id, open)
    return not open
end
