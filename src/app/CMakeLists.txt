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
    theme/Theme.cpp
    theme/Theme.h
    widgets/ChipPainter.cpp
    widgets/ChipPainter.h
    widgets/EmptyStateView.cpp
    widgets/EmptyStateView.h
    widgets/GroupItemDelegate.cpp
    widgets/GroupItemDelegate.h
    widgets/HeaderBar.cpp
    widgets/HeaderBar.h
    widgets/SegmentedControl.cpp
    widgets/SegmentedControl.h
    widgets/ShortcutHintBar.cpp
    widgets/ShortcutHintBar.h
    widgets/TileOverlayPainter.cpp
    widgets/TileOverlayPainter.h
    widgets/Toast.cpp
    widgets/Toast.h
)

qt_add_resources(PhotoDuel "theme"
    PREFIX "/"
    FILES theme/Theme.qss
)

target_include_directories(PhotoDuel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(PhotoDuel PRIVATE PhotoDuelCore Qt6::Widgets)
target_compile_options(PhotoDuel PRIVATE -Wall -Wextra -Wpedantic)
