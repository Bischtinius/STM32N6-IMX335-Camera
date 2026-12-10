# Build the bootloader and the camera application as one firmware.
foreach(context IN ITEMS Appli FSBL)
    if(DEFINED BUILD_CONTEXT AND NOT BUILD_CONTEXT MATCHES "${context}")
        continue()
    endif()
    ExternalProject_Add(${CMAKE_PROJECT_NAME}_${context}
        SOURCE_DIR ${PROJECT_SOURCE_DIR}/${context}
        BINARY_DIR ${CMAKE_BINARY_DIR}/${context}
        PREFIX ${context}
        CONFIGURE_HANDLED_BY_BUILD true
        INSTALL_COMMAND ""
        CMAKE_ARGS -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
            -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}
            -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
        BUILD_ALWAYS true)
endforeach()
