set(formats Standalone)
if(MARKDSP_PLUGINS)
    list(APPEND formats VST3)
    if(APPLE)
        list(APPEND formats AU)
    endif()
endif()

juce_add_plugin(MarkDSPApp
    PRODUCT_NAME "Mark DSP"
    COMPANY_NAME "Mark DSP"
    BUNDLE_ID com.markdsp.app
    PLUGIN_MANUFACTURER_CODE Mdsp
    PLUGIN_CODE Mrk1
    FORMATS ${formats}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Mark DSP needs audio input to hear your guitar."
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(MarkDSPAssets SOURCES
    assets/Barlow-Medium.ttf assets/Barlow-SemiBold.ttf
    assets/BarlowCondensed-Medium.ttf assets/BarlowCondensed-SemiBold.ttf)
set_target_properties(MarkDSPAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(MarkDSPApp PRIVATE Processor.cpp Presets.cpp Widgets.cpp Gear.cpp VisualView.cpp Editor.cpp StandaloneApp.cpp)
target_compile_definitions(MarkDSPApp PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_link_libraries(MarkDSPApp
    PRIVATE markdsp_engine MarkDSPAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
