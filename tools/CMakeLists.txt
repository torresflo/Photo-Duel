qt_add_executable(PhotoDuelInspect PhotoDuelInspect.cpp)
target_link_libraries(PhotoDuelInspect PRIVATE PhotoDuelCore Qt6::Concurrent)
target_compile_options(PhotoDuelInspect PRIVATE -Wall -Wextra -Wpedantic)
