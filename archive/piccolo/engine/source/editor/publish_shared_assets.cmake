# Project builds own their levels and worlds. Keep edited runtime copies intact
# when switching an existing build directory away from the engine example.
foreach(sample IN ITEMS level/1-1.level.json world/hello.world.json)
    if(EXISTS "${OUTPUT}/${sample}" AND EXISTS "${ENGINE_ASSETS}/${sample}")
        file(SHA256 "${OUTPUT}/${sample}" deployed)
        file(SHA256 "${ENGINE_ASSETS}/${sample}" original)
        if(deployed STREQUAL original)
            file(REMOVE "${OUTPUT}/${sample}")
        endif()
    endif()
endforeach()
file(COPY "${ENGINE_ASSETS}/" DESTINATION "${OUTPUT}" PATTERN "level" EXCLUDE PATTERN "world" EXCLUDE)
