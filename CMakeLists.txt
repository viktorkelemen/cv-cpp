cmake_minimum_required(VERSION 3.15)

project(cv_sender VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT DEFINED JUCE_DIR)
    message(FATAL_ERROR "Set JUCE_DIR to the path containing JUCE's CMakeLists.txt (e.g. -DJUCE_DIR=/path/to/JUCE).")
endif()

add_subdirectory(${JUCE_DIR} JUCE)

juce_add_gui_app(cv_sender_app
    PRODUCT_NAME "CV Sender"
    COMPANY_NAME "cv-cpp"
)

add_library(cv_core STATIC
    core/GridModel.cpp
    core/GridModel.h
    core/AdsrEnvelope.cpp
    core/AdsrEnvelope.h
    core/StepState.h
    core/StepStateManager.cpp
    core/StepStateManager.h
    core/ParameterQueue.cpp
    core/ParameterQueue.h
    core/ClockGenerator.cpp
    core/ClockGenerator.h
    core/ZeroCtrlModel.cpp
    core/ZeroCtrlModel.h
    core/ErrorHandler.cpp
    core/ErrorHandler.h
    core/CvOutputRouter.cpp
    core/CvOutputRouter.h
    core/CalibrationData.cpp
    core/CalibrationData.h
    core/CalibrationManager.cpp
    core/CalibrationManager.h
)

target_include_directories(cv_core PUBLIC core)

target_sources(cv_sender_app
    PRIVATE
        apps/cv-sender/Main.cpp
        apps/cv-sender/MainComponent.cpp
        apps/cv-sender/MainComponent.h
        apps/cv-sender/GridComponent.cpp
        apps/cv-sender/GridComponent.h
)

target_include_directories(cv_sender_app
    PRIVATE
        apps/cv-sender
        core
)

target_compile_definitions(cv_sender_app
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(cv_sender_app
    PRIVATE
        cv_core
        juce::juce_gui_basics
        juce::juce_gui_extra
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_utils
)

juce_add_gui_app(zero_ctrl_app
    PRODUCT_NAME "Zero CTRL"
    COMPANY_NAME "cv-cpp"
)

target_sources(zero_ctrl_app
    PRIVATE
        apps/zero-ctrl/Main.cpp
        apps/zero-ctrl/MainComponent.cpp
        apps/zero-ctrl/MainComponent.h
        apps/zero-ctrl/StepButton.cpp
        apps/zero-ctrl/StepButton.h
        apps/zero-ctrl/LedMeter.cpp
        apps/zero-ctrl/LedMeter.h
)

target_include_directories(zero_ctrl_app
    PRIVATE
        apps/zero-ctrl
        core
)

target_compile_definitions(zero_ctrl_app
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(zero_ctrl_app
    PRIVATE
        cv_core
        juce::juce_gui_basics
        juce::juce_gui_extra
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_utils
)

juce_add_gui_app(es8_calibration_app
    PRODUCT_NAME "ES-8 Calibration Tool"
    COMPANY_NAME "cv-cpp"
)

target_sources(es8_calibration_app
    PRIVATE
        apps/calibration-tool/Main.cpp
        apps/calibration-tool/MainComponent.cpp
        apps/calibration-tool/MainComponent.h
)

target_include_directories(es8_calibration_app
    PRIVATE
        apps/calibration-tool
)

target_compile_definitions(es8_calibration_app
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(es8_calibration_app
    PRIVATE
        juce::juce_gui_basics
        juce::juce_gui_extra
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_utils
)

enable_testing()

add_executable(grid_model_tests
    tests/GridModelTests.cpp
)

target_link_libraries(grid_model_tests
    PRIVATE
        cv_core
)

add_test(NAME GridModelTests COMMAND grid_model_tests)
