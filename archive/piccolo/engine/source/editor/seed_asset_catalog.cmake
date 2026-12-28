# A fresh deployment must inherit renamed asset IDs. Existing deployments own their catalog.
file(GLOB catalogs "${SOURCE}/.asset-registry-*.json")
foreach(catalog IN LISTS catalogs)
  get_filename_component(name "${catalog}" NAME)
  if(NOT EXISTS "${OUTPUT}/${name}" AND NOT IS_SYMLINK "${OUTPUT}/${name}")
    file(COPY "${catalog}" DESTINATION "${OUTPUT}")
  endif()
endforeach()
