// clang-format off

import QtQuick 2.7
import QtQuick.Window 2.2
import QtLocation 5.8
import QtPositioning 5.6
import QtQuick.Controls 2.2
import QtQuick.Layouts 1.3

Map
{
    property variant cttc: QtPositioning.coordinate(41.27504, 1.987709)

    id: map
    height: 300

    // Set from C++ (MainWindow::loadMap). A non-empty repository means a
    // Thunderforest API key was found; otherwise fall back to Esri (no key needed).
    property bool useThunderforest: mapProvidersRepository !== ""

    property Plugin thunderforestPlugin: Plugin {
        name: "osm"
        PluginParameter {
            name: "osm.mapping.providersrepository.address"
            value: mapProvidersRepository
        }
        PluginParameter {
            name: "osm.mapping.cache.directory"
            value: mapTileCacheDirectory
        }
        PluginParameter {
            name: "osm.mapping.offline.directory"
            value: ":/offline_tiles/"
        }
    }

    property Plugin esriPlugin: Plugin {
        name: "esri"
        PluginParameter {
            name: "esri.mapping.maximumZoomLevel"
            value: 19.90
        }
    }

    anchors.fill: parent
    plugin: useThunderforest ? thunderforestPlugin : esriPlugin
    activeMapType: map.supportedMapTypes[0] // OSM plugin: "street" = our Thunderforest provider file.
    zoomLevel: 14
    center: cttc

    MapPolyline // Path of the vehicle.
    {
        line.width: 3
        line.color: "red"
        opacity: 0.3
        path: m_monitor_pvt_wrapper.path
        visible: show_path.checked
    }

    MapQuickItem // Current position of the vehicle.
    {
        id: vehicle
        coordinate: m_monitor_pvt_wrapper.position

        anchorPoint.x: icon.width/2
        anchorPoint.y: icon.height/2

        sourceItem: Rectangle
        {
            id: icon
            width: 10
            height: 10
            radius: width/2
            color: "red"
        }

    }
    
    MapCircle // u-blox horizontal accuracy estimate (hAcc, roughly 1-sigma).
    {
        center: m_ublox_track.position
        radius: m_ublox_track.hAcc      // metres: MapCircle radius is in metres on the ground
        color: Qt.rgba(0, 0, 1, 0.12)
        border.color: "blue"
        border.width: 1
        visible: show_ublox.checked && m_ublox_track.position.isValid
    }

    MapPolyline // Path of the u-blox receiver.
    {
        line.width: 3
        line.color: "blue"
        opacity: 0.5
        path: m_ublox_track.path
        visible: show_ublox.checked
    }

    MapQuickItem // Current position of the u-blox receiver.
    {
        id: ublox
        coordinate: m_ublox_track.position
        visible: show_ublox.checked

        anchorPoint.x: ubloxIcon.width/2
        anchorPoint.y: ubloxIcon.height/2

        sourceItem: Rectangle
        {
            id: ubloxIcon
            width: 10
            height: 10
            radius: width/2
            color: "blue"
            border.color: "white"
            border.width: 1
        }

        // Follow the u-blox only while gnss-sdr has no position of its own.
        onCoordinateChanged:
        {
            if (follow.checked && !m_monitor_pvt_wrapper.position.isValid && coordinate.isValid)
            {
                map.center = coordinate;
            }
        }
    }


    ColumnLayout
    {
        CheckBox // Show Path CheckBox.
        {
            id: show_path
            checked: true
            text: "Show Path"
        }

        CheckBox // Follow CheckBox.
        {
            id: follow
            checked: true
            text: "Follow"
        }

        CheckBox // Show u-blox CheckBox.
        {
            id: show_ublox
            checked: true
            text: "Show u-blox"
        }

        Label // u-blox fix status.
        {
            text: "u-blox: " + m_ublox_track.fixText
            color: m_ublox_track.hasFix ? "blue" : "gray"
            padding: 4
            background: Rectangle { color: "white"; opacity: 0.7; radius: 3 }
        }

    }

    Connections
    {
        target: vehicle
        onCoordinateChanged:
        {
            if (follow.checked)
            {
                map.center = m_monitor_pvt_wrapper.position;
            }
        }
    }
}
