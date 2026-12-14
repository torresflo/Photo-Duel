add_library(PhotoDuelTestSupport STATIC support/TiffBuilder.cpp support/TiffBuilder.h)
target_include_directories(PhotoDuelTestSupport PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(PhotoDuelTestSupport PUBLIC Qt6::Core)

function(add_photo_duel_test folder name)
    qt_add_executable(${name} ${folder}/${name}.cpp)
    target_link_libraries(${name} PRIVATE PhotoDuelCore PhotoDuelTestSupport Qt6::Test)
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    photo_duel_copy_onnx_runtime(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endfunction()

add_photo_duel_test(metadata ExifParserTest)
add_photo_duel_test(metadata JpegHeaderReaderTest)
add_photo_duel_test(metadata PhotoMetadataReaderTest)

add_photo_duel_test(analysis FolderScannerTest)
add_photo_duel_test(analysis FolderAnalyzerTest)
add_photo_duel_test(analysis AnalysisRunnerTest)
add_photo_duel_test(analysis PhotoDescriptionTest)
add_photo_duel_test(analysis AnalysisCacheTest)

add_photo_duel_test(imaging ColorHistogramTest)
add_photo_duel_test(imaging PerceptualHasherTest)
add_photo_duel_test(imaging SharpnessEstimatorTest)

add_photo_duel_test(grouping GeoDistanceTest)
add_photo_duel_test(grouping PhotoGrouperTest)
add_photo_duel_test(grouping GroupingSettingsTest)
add_photo_duel_test(grouping PhotoMatcherTest)
add_photo_duel_test(grouping ExactDuplicateFinderTest)

add_photo_duel_test(loading PhotoImageLoaderTest)
add_photo_duel_test(loading PhotoImageCacheTest)

add_photo_duel_test(faces FaceAnalysisTest)
add_photo_duel_test(faces FaceDetectorTest)
add_photo_duel_test(faces FaceSettingsTest)

add_photo_duel_test(culling DecisionStoreTest)
add_photo_duel_test(culling CullingSessionTest)

add_photo_duel_test(comparison ComparisonGeometryTest)
add_photo_duel_test(comparison ComparisonSelectionTest)
add_photo_duel_test(comparison BestPhotoPickerTest)
add_photo_duel_test(comparison BlinkFinderTest)
add_photo_duel_test(comparison ChallengerCycleTest)

add_photo_duel_test(trash TrashPlanTest)
add_photo_duel_test(trash TrashOperationTest)
