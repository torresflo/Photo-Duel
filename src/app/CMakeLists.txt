qt_add_executable(PhotoDuel WIN32
    AppSettings.cpp
    AppSettings.h
    CountText.cpp
    CountText.h
    main.cpp
    MainWindow.cpp
    MainWindow.h
    MainWindowUi.cpp
    MainWindowUi.h
    controllers/ApplyDecisionsFlow.cpp
    controllers/ApplyDecisionsFlow.h
    controllers/DecisionController.cpp
    controllers/DecisionController.h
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
    views/ComparisonView.cpp
    views/ComparisonView.h
    views/GroupListPanel.cpp
    views/GroupListPanel.h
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

qt_add_resources(PhotoDuel "icons"
    PREFIX "/"
    FILES
        icons/PhotoDuel-16.png
        icons/PhotoDuel-24.png
        icons/PhotoDuel-32.png
        icons/PhotoDuel-48.png
        icons/PhotoDuel-64.png
        icons/PhotoDuel-128.png
        icons/PhotoDuel-256.png
)

if(WIN32)
    target_sources(PhotoDuel PRIVATE PhotoDuel.rc)
endif()

configure_file(Version.h.in Version.h @ONLY)

target_include_directories(PhotoDuel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(PhotoDuel PRIVATE PhotoDuelCore Qt6::Widgets)
target_compile_options(PhotoDuel PRIVATE -Wall -Wextra -Wpedantic)

install(TARGETS PhotoDuel RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

qt_generate_deploy_app_script(
    TARGET PhotoDuel
    OUTPUT_SCRIPT photo_duel_deploy_script
    NO_TRANSLATIONS
    DEPLOY_TOOL_OPTIONS
        --no-opengl-sw
        --no-system-d3d-compiler
        --no-system-dxc-compiler
        --skip-plugin-types generic,iconengines,networkinformation,tls
        --exclude-plugins qgif,qicns,qico,qsvg,qtga,qtiff,qwbmp,qwebp,qsqlibase,qsqlmimer,qsqloci,qsqlodbc,qsqlpsql
)
install(SCRIPT ${photo_duel_deploy_script})
