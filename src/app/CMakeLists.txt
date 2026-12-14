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
    dialogs/FaceDialog.cpp
    dialogs/FaceDialog.h
    dialogs/GroupingDialog.cpp
    dialogs/GroupingDialog.h
    dialogs/ShortcutDialog.cpp
    dialogs/ShortcutDialog.h
    filemanager/FileManager.h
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
    widgets/FaceIconPainter.cpp
    widgets/FaceIconPainter.h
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

configure_file(Version.h.in Version.h @ONLY)

target_include_directories(PhotoDuel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(PhotoDuel PRIVATE PhotoDuelCore Qt6::Widgets)
target_compile_definitions(PhotoDuel PRIVATE PHOTO_DUEL_APPLICATION_ID="${PHOTO_DUEL_APPLICATION_ID}")
target_compile_options(PhotoDuel PRIVATE -Wall -Wextra -Wpedantic)

photo_duel_copy_onnx_runtime(PhotoDuel)

install(TARGETS PhotoDuel RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(IMPORTED_RUNTIME_ARTIFACTS onnxruntime::onnxruntime
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})

if(WIN32)
    target_sources(PhotoDuel PRIVATE PhotoDuel.rc filemanager/FileManagerWindows.cpp)
    set(photo_duel_platform_deploy_options
        DEPLOY_TOOL_OPTIONS --no-opengl-sw --no-system-d3d-compiler --no-system-dxc-compiler
    )
else()
    target_sources(PhotoDuel PRIVATE filemanager/FileManagerUnix.cpp)
    target_link_libraries(PhotoDuel PRIVATE Qt6::DBus)

    configure_file(${PROJECT_SOURCE_DIR}/packaging/linux/PhotoDuel.desktop.in ${PHOTO_DUEL_APPLICATION_ID}.desktop @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${PHOTO_DUEL_APPLICATION_ID}.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES icons/PhotoDuel-256.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
            RENAME ${PHOTO_DUEL_APPLICATION_ID}.png)

    # Qt deploys only the xcb platform by default: Wayland sessions need their own plugin.
    set(photo_duel_platform_deploy_options INCLUDE_PLUGINS qwayland)
endif()

qt_generate_deploy_app_script(
    TARGET PhotoDuel
    OUTPUT_SCRIPT photo_duel_deploy_script
    NO_TRANSLATIONS
    EXCLUDE_PLUGIN_TYPES generic iconengines networkinformation tls egldeviceintegrations
    EXCLUDE_PLUGINS
        qgif qicns qico qsvg qtga qtiff qwbmp qwebp
        qsqlibase qsqlmimer qsqlmysql qsqloci qsqlodbc qsqlpsql
    ${photo_duel_platform_deploy_options}
)
install(SCRIPT ${photo_duel_deploy_script})
