add_executable(wavinfo wavinfo.c)
target_link_libraries(wavinfo PRIVATE fldigi wavutil)
target_compile_options(wavinfo PRIVATE ${FLDIGI_STRICT_FLAGS})
