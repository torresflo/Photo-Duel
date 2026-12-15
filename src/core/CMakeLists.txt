add_library(PhotoDuelCore STATIC
    analysis/AnalysisCache.cpp
    analysis/AnalysisCache.h
    analysis/AnalysisRunner.cpp
    analysis/AnalysisRunner.h
    analysis/FolderAnalyzer.cpp
    analysis/FolderAnalyzer.h
    analysis/FolderScanner.cpp
    analysis/FolderScanner.h
    analysis/PhotoDescription.cpp
    analysis/PhotoDescription.h
    analysis/PhotoRecord.h
    comparison/BestPhotoPicker.cpp
    comparison/BestPhotoPicker.h
    comparison/BlinkFinder.cpp
    comparison/BlinkFinder.h
    comparison/ChallengerCycle.cpp
    comparison/ChallengerCycle.h
    comparison/ComparisonGeometry.cpp
    comparison/ComparisonGeometry.h
    comparison/ComparisonSelection.cpp
    comparison/ComparisonSelection.h
    comparison/ViewMode.h
    culling/CullingSession.cpp
    culling/CullingSession.h
    culling/Decision.h
    culling/DecisionCommand.cpp
    culling/DecisionCommand.h
    culling/DecisionStore.cpp
    culling/DecisionStore.h
    faces/FaceAnalysis.cpp
    faces/FaceAnalysis.h
    faces/FaceAnalyzer.cpp
    faces/FaceAnalyzer.h
    faces/FaceDetector.cpp
    faces/FaceDetector.h
    faces/FaceLandmarker.cpp
    faces/FaceLandmarker.h
    faces/FaceParameters.h
    faces/FaceSettings.cpp
    faces/FaceSettings.h
    faces/InferenceSession.cpp
    faces/InferenceSession.h
    grouping/DisjointSet.cpp
    grouping/DisjointSet.h
    grouping/ExactDuplicateFinder.cpp
    grouping/ExactDuplicateFinder.h
    grouping/GeoDistance.cpp
    grouping/GeoDistance.h
    grouping/GroupingParameters.h
    grouping/GroupingSettings.cpp
    grouping/GroupingSettings.h
    grouping/PhotoGrouper.cpp
    grouping/PhotoGrouper.h
    grouping/PhotoMatcher.cpp
    grouping/PhotoMatcher.h
    imaging/ColorHistogram.cpp
    imaging/ColorHistogram.h
    imaging/PerceptualHasher.cpp
    imaging/PerceptualHasher.h
    imaging/SharpnessEstimator.cpp
    imaging/SharpnessEstimator.h
    loading/PhotoImageCache.cpp
    loading/PhotoImageCache.h
    loading/PhotoImageLoader.cpp
    loading/PhotoImageLoader.h
    loading/ThumbnailCache.cpp
    loading/ThumbnailCache.h
    metadata/ExifParser.cpp
    metadata/ExifParser.h
    metadata/JpegHeaderReader.cpp
    metadata/JpegHeaderReader.h
    metadata/PhotoMetadata.h
    metadata/PhotoMetadataReader.cpp
    metadata/PhotoMetadataReader.h
    metadata/TiffByteReader.cpp
    metadata/TiffByteReader.h
    storage/FolderDatabase.cpp
    storage/FolderDatabase.h
    trash/SystemTrash.cpp
    trash/SystemTrash.h
    trash/TrashOperation.cpp
    trash/TrashOperation.h
    trash/TrashPlan.cpp
    trash/TrashPlan.h
)

if(WIN32)
    target_sources(PhotoDuelCore PRIVATE trash/SystemTrashWindows.cpp)
else()
    target_sources(PhotoDuelCore PRIVATE trash/SystemTrashUnix.cpp)
endif()

target_include_directories(PhotoDuelCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
qt_add_resources(PhotoDuelCore "faceModels"
    PREFIX "/"
    FILES
        faces/models/face_detection_yunet_2023mar.onnx
        faces/models/face_landmarker_Nx3x256x256.onnx
)

target_link_libraries(PhotoDuelCore PUBLIC Qt6::Core Qt6::Gui Qt6::Concurrent Qt6::Sql)
target_link_libraries(PhotoDuelCore PRIVATE onnxruntime::onnxruntime)
target_compile_options(PhotoDuelCore PRIVATE -Wall -Wextra -Wpedantic)
