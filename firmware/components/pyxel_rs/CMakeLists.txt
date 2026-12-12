# Builds the Rust staticlib (Pyxel core + C ABI) with cargo and links it in.
idf_component_register(REQUIRES pthread newlib esp_timer tab5_pyxel_port)

set(RUST_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../rust")
set(RUST_TARGET "riscv32imafc-esp-espidf")
set(RUST_LIB "${RUST_DIR}/target/${RUST_TARGET}/release/libpyxel_tab5.a")

add_custom_target(pyxel_rs_cargo
    COMMAND ${CMAKE_COMMAND} -E env
            CC=${CMAKE_C_COMPILER} AR=${CMAKE_AR}
            CARGO_TARGET_DIR=${RUST_DIR}/target
            cargo build --release
    WORKING_DIRECTORY ${RUST_DIR}
    BYPRODUCTS ${RUST_LIB}
    USES_TERMINAL
    COMMENT "cargo build (pyxel-core for ${RUST_TARGET})")

add_library(pyxel_rs_lib STATIC IMPORTED GLOBAL)
set_target_properties(pyxel_rs_lib PROPERTIES IMPORTED_LOCATION ${RUST_LIB})
add_dependencies(pyxel_rs_lib pyxel_rs_cargo)
# The Rust archive calls back into the port (pyxel_port_*) and into newlib /
# pthread, so list them again after it inside a link group.
target_link_libraries(${COMPONENT_LIB} INTERFACE
    "-Wl,--start-group"
    "${RUST_LIB}"
    "$<TARGET_FILE:__idf_tab5_pyxel_port>"
    "$<TARGET_FILE:__idf_pthread>"
    "$<TARGET_FILE:__idf_newlib>"
    "-Wl,--end-group")
add_dependencies(${COMPONENT_LIB} pyxel_rs_cargo)
