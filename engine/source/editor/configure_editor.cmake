# The generator may append a configuration directory to the editor output path.
file(REAL_PATH "${OUTPUT_DIR}" editor_dir)
file(REAL_PATH "${ASSET_ROOT}" asset_dir)
file(RELATIVE_PATH BINARY_ROOT_FOLDER "${editor_dir}" "${asset_dir}")
if(BINARY_ROOT_FOLDER STREQUAL "")
  set(BINARY_ROOT_FOLDER ".")
endif()
configure_file("${INPUT}" "${OUTPUT_DIR}/PiccoloEditor.ini" @ONLY)
