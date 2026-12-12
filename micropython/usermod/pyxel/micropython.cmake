# `_pyxel` user C module (wrapped by the frozen modules/pyxel.py).
add_library(usermod_pyxel INTERFACE)
target_sources(usermod_pyxel INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/modpyxel.c
    ${CMAKE_CURRENT_LIST_DIR}/modcube.c
    ${CMAKE_CURRENT_LIST_DIR}/vfs_bridge.c
)
target_include_directories(usermod_pyxel INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../../../firmware/components/tab5_pyxel_port/include
)
target_link_libraries(usermod INTERFACE usermod_pyxel)
