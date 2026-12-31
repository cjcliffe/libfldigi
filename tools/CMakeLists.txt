add_executable(wavinfo wavinfo.c)
target_link_libraries(wavinfo PRIVATE fldigi wavutil)
target_compile_options(wavinfo PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(rttydecode rttydecode.c)
target_link_libraries(rttydecode PRIVATE fldigi wavutil)
target_compile_options(rttydecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(cwdecode cwdecode.c)
target_link_libraries(cwdecode PRIVATE fldigi wavutil)
target_compile_options(cwdecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(domexdecode domexdecode.c)
target_link_libraries(domexdecode PRIVATE fldigi wavutil)
target_compile_options(domexdecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(mfskdecode mfskdecode.c)
target_link_libraries(mfskdecode PRIVATE fldigi wavutil)
target_compile_options(mfskdecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(oliviadecode oliviadecode.c)
target_link_libraries(oliviadecode PRIVATE fldigi wavutil)
target_compile_options(oliviadecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(contestiadecode contestiadecode.c)
target_link_libraries(contestiadecode PRIVATE fldigi wavutil)
target_compile_options(contestiadecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(thordecode thordecode.c)
target_link_libraries(thordecode PRIVATE fldigi wavutil)
target_compile_options(thordecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(pskdecode pskdecode.c)
target_link_libraries(pskdecode PRIVATE fldigi wavutil)
target_compile_options(pskdecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(throbdecode throbdecode.c)
target_link_libraries(throbdecode PRIVATE fldigi wavutil)
target_compile_options(throbdecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(ifkpdecode ifkpdecode.c)
target_link_libraries(ifkpdecode PRIVATE fldigi wavutil)
target_compile_options(ifkpdecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(fsqdecode fsqdecode.c)
target_link_libraries(fsqdecode PRIVATE fldigi wavutil)
target_compile_options(fsqdecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(dtmfdecode dtmfdecode.c)
target_link_libraries(dtmfdecode PRIVATE fldigi wavutil)
target_compile_options(dtmfdecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(felddecode felddecode.c)
target_link_libraries(felddecode PRIVATE fldigi wavutil)
target_compile_options(felddecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(navtexdecode navtexdecode.c)
target_link_libraries(navtexdecode PRIVATE fldigi wavutil)
target_compile_options(navtexdecode PRIVATE ${FLDIGI_STRICT_FLAGS})

add_executable(mt63decode mt63decode.c)
target_link_libraries(mt63decode PRIVATE fldigi wavutil)
target_compile_options(mt63decode PRIVATE ${FLDIGI_STRICT_FLAGS})
