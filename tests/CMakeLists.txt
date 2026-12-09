add_library(PhotoDuelTestSupport STATIC TiffBuilder.cpp TiffBuilder.h)
target_include_directories(PhotoDuelTestSupport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(PhotoDuelTestSupport PUBLIC Qt6::Core)

function(add_photo_duel_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE PhotoDuelCore PhotoDuelTestSupport Qt6::Test)
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endfunction()

add_photo_duel_test(ExifParserTest)
add_photo_duel_test(JpegHeaderReaderTest)
add_photo_duel_test(PhotoMetadataReaderTest)
add_photo_duel_test(FolderScannerTest)
