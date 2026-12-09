qt_add_executable(PhotoDuel WIN32
    GroupFilterModel.cpp
    GroupFilterModel.h
    GroupingDialog.cpp
    GroupingDialog.h
    GroupListModel.cpp
    GroupListModel.h
    GroupView.cpp
    GroupView.h
    main.cpp
    MainWindow.cpp
    MainWindow.h
    ShortcutDialog.cpp
    ShortcutDialog.h
)

target_link_libraries(PhotoDuel PRIVATE PhotoDuelCore Qt6::Widgets)
target_compile_options(PhotoDuel PRIVATE -Wall -Wextra -Wpedantic)
