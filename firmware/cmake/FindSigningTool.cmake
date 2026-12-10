# Allow an explicit path, then search PATH and the Linux STM32CubeIDE bundles.
if(NOT SIGNING_TOOL AND DEFINED ENV{STM32_SIGNING_TOOL})
    set(SIGNING_TOOL "$ENV{STM32_SIGNING_TOOL}" CACHE FILEPATH "STM32 signing tool")
endif()

if(NOT SIGNING_TOOL)
    file(GLOB _cube_programmer_bins
        "/opt/st/stm32cubeide*/plugins/com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.*/tools/bin")
    find_program(SIGNING_TOOL NAMES STM32_SigningTool_CLI
        HINTS ${_cube_programmer_bins}
        DOC "Path to STM32_SigningTool_CLI")
endif()

if(NOT SIGNING_TOOL OR NOT EXISTS "${SIGNING_TOOL}")
    message(FATAL_ERROR "STM32_SigningTool_CLI not found. Set STM32_SIGNING_TOOL to its full path and reconfigure.")
endif()
