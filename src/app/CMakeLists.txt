qt_add_executable(PhotoDuel WIN32
    GroupView.cpp
    GroupView.h
    main.cpp
    MainWindow.cpp
    MainWindow.h
    dialogs/GroupingDialog.cpp
    dialogs/GroupingDialog.h
    dialogs/ShortcutDialog.cpp
    dialogs/ShortcutDialog.h
    models/GroupFilterModel.cpp
    models/GroupFilterModel.h
    models/GroupListModel.cpp
    models/GroupListModel.h
)

target_include_directories(PhotoDuel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(PhotoDuel PRIVATE PhotoDuelCore Qt6::Widgets)
target_compile_options(PhotoDuel PRIVATE -Wall -Wextra -Wpedantic)
