add_library(caelestia-nyxelia STATIC
    launcher.cpp
    legacyargs.cpp
    legacyconfig.cpp
    packages.cpp
    progress.cpp
    search.cpp
    updatenode.cpp
)
add_include(caelestia-nyxelia)
target_link_libraries(caelestia-nyxelia PUBLIC caelestia-parser PRIVATE caelestia-common caelestia-dots caelestia::caelestia)
