qt_add_executable(PhotoDuelInspect PhotoDuelInspect.cpp)
target_link_libraries(PhotoDuelInspect PRIVATE PhotoDuelCore)
target_compile_options(PhotoDuelInspect PRIVATE -Wall -Wextra -Wpedantic)
