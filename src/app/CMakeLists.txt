qt_add_executable(PhotoDuel WIN32
    main.cpp
    MainWindow.cpp
    MainWindow.h
)

target_link_libraries(PhotoDuel PRIVATE PhotoDuelCore Qt6::Widgets)
target_compile_options(PhotoDuel PRIVATE -Wall -Wextra -Wpedantic)
