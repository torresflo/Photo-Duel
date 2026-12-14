# CPack pre-build script of the AppImage. The AppRun the generator writes is executable by its owner
# only, which appimagetool refuses: a symbolic link to the executable has the executable's permissions.
file(CREATE_LINK "${CPACK_PHOTO_DUEL_APPRUN_TARGET}" "${CPACK_TEMPORARY_INSTALL_DIRECTORY}/AppRun" SYMBOLIC)
