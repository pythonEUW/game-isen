
cmake_minimum_required(VERSION 3.16)

project(game_isen LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Pour l'autocompletion dans Zed (clangd)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Recherche des bibliotheques
find_package(PkgConfig REQUIRED)

pkg_check_modules(ENET REQUIRED IMPORTED_TARGET libenet)

find_package(raylib CONFIG QUIET)
if(TARGET raylib)
    set(RAYLIB_TARGET raylib)
else()
    pkg_check_modules(RAYLIB REQUIRED IMPORTED_TARGET raylib)
    set(RAYLIB_TARGET PkgConfig::RAYLIB)
endif()

# ==========================================
# Shared - Code commun
# ==========================================

add_library(shared STATIC
    shared/src/protocol.c
    shared/game/map.c
)

target_include_directories(shared PUBLIC
    shared/include
    shared/game
)

# ==========================================
# Client - raylib + ENet
# ==========================================

add_executable(client
    client/src/main.c
    client/src/menu.c
    client/src/game.c
    client/src/network_client.c
    client/src/levelup.c
    client/src/sound.c
)

target_include_directories(client PRIVATE
    client/include
)

# Chemin absolu des sprites : le client marche quel que soit le dossier de lancement.
target_compile_definitions(client PRIVATE
    ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets"
)

target_link_libraries(client PRIVATE
    shared
    ${RAYLIB_TARGET}
    PkgConfig::ENET
    m
)

# Copie les assets (ex: assets/spell.png) à côté du binaire client
add_custom_command(TARGET client POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/client/assets
            $<TARGET_FILE_DIR:client>/assets
)

# ==========================================
# Serveur - ENet
# ==========================================

add_executable(server
    server/src/main.c
    server/src/server.c
    server/src/network_server.c
    server/src/enemy.c
    server/src/world.c
    server/src/player.c
    server/src/spell.c
)

target_include_directories(server PRIVATE
    server/include
)

target_link_libraries(server PRIVATE
    shared
    ${RAYLIB_TARGET}
    PkgConfig::ENET
    m
)
