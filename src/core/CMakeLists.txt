add_library(PhotoDuelCore STATIC
    AnalysisCache.cpp
    AnalysisCache.h
    ComparisonGeometry.cpp
    ComparisonGeometry.h
    CullingSession.cpp
    CullingSession.h
    Decision.h
    DecisionCommand.cpp
    DecisionCommand.h
    DecisionStore.cpp
    DecisionStore.h
    DisjointSet.cpp
    DisjointSet.h
    ExactDuplicateFinder.cpp
    ExactDuplicateFinder.h
    ExifParser.cpp
    ExifParser.h
    FolderAnalyzer.cpp
    FolderAnalyzer.h
    FolderDatabase.cpp
    FolderDatabase.h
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
    PhotoImageCache.cpp
    PhotoImageCache.h
    PhotoImageLoader.cpp
    PhotoImageLoader.h
    PhotoMetadata.h
    PhotoMetadataReader.cpp
    PhotoMetadataReader.h
    PhotoRecord.h
    RecycleBin.cpp
    RecycleBin.h
    ThumbnailCache.cpp
    ThumbnailCache.h
    TiffByteReader.cpp
    TiffByteReader.h
    TrashOperation.cpp
    TrashOperation.h
    TrashPlan.cpp
    TrashPlan.h
)

target_include_directories(PhotoDuelCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(PhotoDuelCore PUBLIC Qt6::Core Qt6::Gui Qt6::Concurrent Qt6::Sql)
target_compile_options(PhotoDuelCore PRIVATE -Wall -Wextra -Wpedantic)
