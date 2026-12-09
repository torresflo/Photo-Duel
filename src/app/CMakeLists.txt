qt_add_executable(PhotoDuel WIN32
    GroupFilterModel.cpp
    GroupFilterModel.h
    GroupingPanel.cpp
    GroupingPanel.h
    GroupListModel.cpp
    GroupListModel.h
    GroupView.cpp
    GroupView.h
    main.cpp
    MainWindow.cpp
    MainWindow.h
    ShortcutOverlay.cpp
    ShortcutOverlay.h
)

target_link_libraries(PhotoDuel PRIVATE PhotoDuelCore Qt6::Widgets)
target_compile_options(PhotoDuel PRIVATE -Wall -Wextra -Wpedantic)
