# Windows ships an unrelated onnxruntime.dll in System32, which is searched before the PATH:
# every executable gets its own copy of the runtime next to it.
function(photo_duel_copy_onnx_runtime target)
    if(WIN32)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:onnxruntime::onnxruntime> $<TARGET_FILE_DIR:${target}>
            VERBATIM)
    endif()
endfunction()
