-- Return a route key, not a file path. Returning nil leaves the current map active.
function on_interact(id)
    -- Optional departure rules never gate travel or imply that loading succeeded.
    game.emit(id)
    return id
end
