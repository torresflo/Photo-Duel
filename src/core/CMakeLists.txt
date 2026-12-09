add_library(PhotoDuelCore STATIC
    ExifParser.cpp
    ExifParser.h
    FolderScanner.cpp
    FolderScanner.h
    JpegHeaderReader.cpp
    JpegHeaderReader.h
    PhotoMetadata.h
    PhotoMetadataReader.cpp
    PhotoMetadataReader.h
    TiffByteReader.cpp
    TiffByteReader.h
)

target_include_directories(PhotoDuelCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(PhotoDuelCore PUBLIC Qt6::Core Qt6::Gui)
target_compile_options(PhotoDuelCore PRIVATE -Wall -Wextra -Wpedantic)
