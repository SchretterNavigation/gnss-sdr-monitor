set(Boost_USE_STATIC_LIBS OFF)
find_package(Boost REQUIRED)
if(NOT Boost_FOUND)
     message(FATAL_ERROR "Fatal error: Boost required.")
endif()

find_package(Protobuf REQUIRED)
if(${Protobuf_VERSION} VERSION_LESS "3.0.0")
     message(FATAL_ERROR "Fatal error: Protocol Buffers > v3.0.0 required.")
endif()
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${CMAKE_SOURCE_DIR}/src/protobuf/gnss_synchro.proto)
set_property(SOURCE ${PROTO_SRCS} PROPERTY SKIP_AUTOGEN ON)
set_property(SOURCE ${PROTO_HDRS} PROPERTY SKIP_AUTOGEN ON)

protobuf_generate_cpp(PROTO_SRCS2 PROTO_HDRS2 ${CMAKE_SOURCE_DIR}/src/protobuf/monitor_pvt.proto)
set_property(SOURCE ${PROTO_SRCS2} PROPERTY SKIP_AUTOGEN ON)
set_property(SOURCE ${PROTO_HDRS2} PROPERTY SKIP_AUTOGEN ON)

protobuf_generate_cpp(PROTO_SRCS3 PROTO_HDRS3 ${CMAKE_SOURCE_DIR}/src/protobuf/acq_grid.proto)
set_property(SOURCE ${PROTO_SRCS3} PROPERTY SKIP_AUTOGEN ON)
set_property(SOURCE ${PROTO_HDRS3} PROPERTY SKIP_AUTOGEN ON)

find_package(Qt5 COMPONENTS Core Gui Widgets Network PrintSupport Quick QuickWidgets Positioning Charts DataVisualization SerialPort REQUIRED)
if(NOT Qt5_FOUND)
     message(FATAL_ERROR "Fatal error: Qt5 required.")
endif(NOT Qt5_FOUND)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(QT5_LIBRARIES
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    Qt5::Network
    Qt5::PrintSupport
    Qt5::Quick
    Qt5::QuickWidgets
    Qt5::Positioning
    Qt5::Charts
    Qt5::DataVisualization
    Qt5::SerialPort
)

set(TARGET ${CMAKE_PROJECT_NAME})

set(SOURCES
    channel_table_model.cpp
    cn0_delegate.cpp
    constellation_delegate.cpp
    doppler_delegate.cpp
    led_delegate.cpp
    main.cpp
    main_window.cpp
    monitor_pvt_wrapper.cpp
    preferences_dialog.cpp
    telecommand_widget.cpp
    telnet_manager.cpp
    altitude_widget.cpp
    dop_widget.cpp
    acquisition_widget.cpp
    acq_grid_assembler.cpp
    acq_heatmap_widget.cpp
    acq_surface_widget.cpp
    ubx_parser.cpp
    ublox_receiver.cpp
    ublox_track.cpp
    ublox_logger.cpp
    ${PROTO_SRCS}
    ${PROTO_SRCS2}
    ${PROTO_SRCS3}
)

set(UI_SOURCES
    main_window.ui
    preferences_dialog.ui
    telecommand_widget.ui
)

set(RESOURCES
    resources.qrc
)

add_executable(${TARGET} ${SOURCES} ${UI_SOURCES} ${RESOURCES})

# Absolute path of the repo, so runtime files (settings, logs) land inside it
# no matter which directory the monitor is started from
target_compile_definitions(${TARGET} PRIVATE GNSS_SDR_MONITOR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

target_link_libraries(${TARGET} PUBLIC ${QT5_LIBRARIES} Boost::boost protobuf::libprotobuf)

install(TARGETS ${TARGET} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
