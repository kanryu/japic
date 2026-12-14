if(NOT DEFINED INPUT OR NOT DEFINED OUTPUT)
    message(FATAL_ERROR "INPUT and OUTPUT are required")
endif()
file(READ "${INPUT}" _japic_espruino_text)
string(REPLACE
    "ejs_create_instance(unsigned int varCount)"
    "ejs_create_instance()"
    _japic_espruino_text "${_japic_espruino_text}")
file(WRITE "${OUTPUT}" "${_japic_espruino_text}")

if(DEFINED WRAPPER)
    file(READ "${WRAPPER}" _japic_espruino_wrapper)
    foreach(_symbol jswrap_object_on jswrap_object_emit jswrap_object_prependListener
                 jswrap_timer_add jswrap_timer_get jswrap_timer_list jswrap_timer_remove)
        string(REPLACE "(void*)${_symbol}" "(void*)0"
            _japic_espruino_wrapper "${_japic_espruino_wrapper}")
    endforeach()
    file(WRITE "${WRAPPER}" "${_japic_espruino_wrapper}")
endif()
