add_library(PhotoDuelCore STATIC
    AnalysisCache.cpp
    AnalysisCache.h
    DisjointSet.cpp
    DisjointSet.h
    ExactDuplicateFinder.cpp
    ExactDuplicateFinder.h
    ExifParser.cpp
    ExifParser.h
    FolderAnalyzer.cpp
    FolderAnalyzer.h
    FolderScanner.cpp
    FolderScanner.h
    GeoDistance.cpp
    GeoDistance.h
    GroupingParameters.h
    JpegHeaderReader.cpp
    JpegHeaderReader.h
    PerceptualHasher.cpp
    PerceptualHasher.h
    PhotoGrouper.cpp
    PhotoGrouper.h
    PhotoMetadata.h
    PhotoMetadataReader.cpp
    PhotoMetadataReader.h
    PhotoRecord.h
    ThumbnailCache.cpp
    ThumbnailCache.h
    ThumbnailLoader.cpp
    ThumbnailLoader.h
    TiffByteReader.cpp
    TiffByteReader.h
)

target_include_directories(PhotoDuelCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(PhotoDuelCore PUBLIC Qt6::Core Qt6::Gui Qt6::Concurrent Qt6::Sql)
target_compile_options(PhotoDuelCore PRIVATE -Wall -Wextra -Wpedantic)
