/*!
 * \file main_window.cpp
 * \brief Implementation of the main window of the gui.
 *
 * \author Álvaro Cebrián Juan, 2018. acebrianjuan(at)gmail.com
 *
 * -----------------------------------------------------------------------
 *
 * Copyright (C) 2010-2019  (see AUTHORS file for a list of contributors)
 *
 * GNSS-SDR is a software defined Global Navigation
 *      Satellite Systems receiver
 *
 * This file is part of GNSS-SDR.
 *
 * GNSS-SDR is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * GNSS-SDR is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with GNSS-SDR. If not, see <https://www.gnu.org/licenses/>.
 *
 * -----------------------------------------------------------------------
 */


#include "main_window.h"
#include "cn0_delegate.h"
#include "constellation_delegate.h"
#include "doppler_delegate.h"
#include "led_delegate.h"
#include "preferences_dialog.h"
#include "ui_main_window.h"
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlContext>
#include <QQmlEngine>
#include <QStandardPaths>
#include <QtCharts>
#include <QtNetwork/QHostAddress>
#include <QtNetwork/QNetworkDatagram>
#include <QSignalBlocker>
#include <iostream>
#include <sstream>
#include <algorithm>

// Settings always live in the repo root (git-ignored), wherever the monitor is started from
#define SETTINGS_FILE_NAME (QString(GNSS_SDR_MONITOR_SOURCE_DIR) + "/gnss_sdr_monitor_settings.conf")

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow), m_settings(SETTINGS_FILE_NAME, QSettings::NativeFormat)
{
    // Use a timer to delay updating the model to a fixed amount of times per
    // second.
    m_updateTimer.setInterval(500);
    m_updateTimer.setSingleShot(true);
    connect(&m_updateTimer, &QTimer::timeout, [this] { m_model->update(); });

    ui->setupUi(this);

    // Monitor_Pvt_Wrapper.
    m_monitorPvtWrapper = new MonitorPvtWrapper();

    // u-blox receiver -> track (the track is exposed to the map QML below)
    m_ubloxTrack = new UbloxTrack(this);
    m_ubloxReceiver = new UbloxReceiver(this);
    m_ubloxLogger = new UbloxLogger(this);
    connect(m_ubloxReceiver, &UbloxReceiver::statusChanged, this,
        [](const QString &s) { qDebug().noquote() << s; });
    connect(m_ubloxReceiver, &UbloxReceiver::navPvtReceived, m_ubloxTrack, &UbloxTrack::addNavPvt);
    connect(m_ubloxReceiver, &UbloxReceiver::bytesReceived, m_ubloxLogger, &UbloxLogger::write);

    // Temporary (RAWX test): one summary line per epoch
    connect(m_ubloxReceiver, &UbloxReceiver::rawxReceived, this, [](const UbxRawx &r) {
        int gps = 0, gal = 0, glo = 0, bds = 0, other = 0, l2 = 0, cp_ok = 0;
        for (const auto &m : r.meas)
            {
                switch (m.gnss_id)
                    {
                    case 0: gps++; if (m.sig_id == 3 || m.sig_id == 4) l2++; break;
                    case 2: gal++; if (m.sig_id == 5 || m.sig_id == 6) l2++; break;
                    case 3: bds++; if (m.sig_id == 2 || m.sig_id == 3) l2++; break;
                    case 6: glo++; if (m.sig_id == 2) l2++; break;
                    default: other++;
                    }
                if (m.cp_valid) cp_ok++;
            }
        qDebug().noquote() << QString("u-blox RAWX week=%1 tow=%2 meas=%3 [GPS %4 GAL %5 GLO %6 BDS %7 other %8] L2-band=%9 cpValid=%10")
                                  .arg(r.week).arg(r.rcv_tow_s, 0, 'f', 3).arg(r.meas.size())
                                  .arg(gps).arg(gal).arg(glo).arg(bds).arg(other).arg(l2).arg(cp_ok);
    });

    startUblox();

    // Telecommand widget.
    m_telecommandDockWidget = new QDockWidget("Telecommand", this);
    m_telecommandWidget = new TelecommandWidget(m_telecommandDockWidget, SETTINGS_FILE_NAME);
    m_telecommandDockWidget->setWidget(m_telecommandWidget);
    addDockWidget(Qt::TopDockWidgetArea, m_telecommandDockWidget);
    connect(m_telecommandWidget, &TelecommandWidget::resetClicked, this, &MainWindow::clearEntries);

    // Map widget.
    m_mapDockWidget = new QDockWidget("Map", this);
    m_mapWidget = new QQuickWidget(this);
    m_mapWidget->rootContext()->setContextProperty("m_monitor_pvt_wrapper", m_monitorPvtWrapper);
    m_mapWidget->rootContext()->setContextProperty("m_ublox_track", m_ubloxTrack); 
    m_mapWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
    loadMap();
    m_mapDockWidget->setWidget(m_mapWidget);
    addDockWidget(Qt::TopDockWidgetArea, m_mapDockWidget);

    // Altitude widget.
    m_altitudeDockWidget = new QDockWidget("Altitude", this);
    m_altitudeWidget = new AltitudeWidget(m_altitudeDockWidget);
    m_altitudeDockWidget->setWidget(m_altitudeWidget);
    addDockWidget(Qt::TopDockWidgetArea, m_altitudeDockWidget);
    connect(m_monitorPvtWrapper, &MonitorPvtWrapper::altitudeChanged, m_altitudeWidget, &AltitudeWidget::addData);
    connect(&m_updateTimer, &QTimer::timeout, m_altitudeWidget, &AltitudeWidget::redraw);

    // Dilution of precision widget.
    m_DOPDockWidget = new QDockWidget("DOP", this);
    m_DOPWidget = new DOPWidget(m_DOPDockWidget);
    m_DOPDockWidget->setWidget(m_DOPWidget);
    addDockWidget(Qt::TopDockWidgetArea, m_DOPDockWidget);
    connect(m_monitorPvtWrapper, &MonitorPvtWrapper::dopChanged, m_DOPWidget, &DOPWidget::addData);
    connect(&m_updateTimer, &QTimer::timeout, m_DOPWidget, &DOPWidget::redraw);

    // AcquisitionWidget. 
    m_acquisitionDockWidget = new QDockWidget("Acquisition", this); 
    m_acquisitionWidget = new AcquisitionWidget(m_acquisitionDockWidget); 
    m_acquisitionDockWidget->setWidget(m_acquisitionWidget); 
    addDockWidget(Qt::TopDockWidgetArea, m_acquisitionDockWidget); 
    connect(&m_updateTimer, &QTimer::timeout, m_acquisitionWidget, &AcquisitionWidget::redraw); 

    // Acquisition Grid Heatmap 
    m_acqHeatmapDockWidget = new QDockWidget("Acquisition Grid", this);
    m_acqHeatmapWidget = new AcqHeatmapWidget(m_acqHeatmapDockWidget);
    m_acqHeatmapDockWidget->setWidget(m_acqHeatmapWidget);
    addDockWidget(Qt::TopDockWidgetArea, m_acqHeatmapDockWidget);

    // Acquisition grid 3D surface.
    m_acqSurfaceDockWidget = new QDockWidget("Acquisition 3D", this);
    m_acqSurfaceWidget = new AcqSurfaceWidget(m_acqSurfaceDockWidget);
    m_acqSurfaceDockWidget->setWidget(m_acqSurfaceWidget);
    addDockWidget(Qt::TopDockWidgetArea, m_acqSurfaceDockWidget);

    // QMenuBar.
    ui->actionQuit->setIcon(QIcon::fromTheme("application-exit"));
    ui->actionQuit->setShortcuts(QKeySequence::Quit);

    ui->actionPreferences->setIcon(QIcon::fromTheme("preferences-desktop"));
    ui->actionPreferences->setShortcuts(QKeySequence::Preferences);

    connect(ui->actionQuit, &QAction::triggered, qApp, &QApplication::quit);
    connect(ui->actionPreferences, &QAction::triggered, this, &MainWindow::showPreferences);

    // QToolbar.
    m_start = ui->mainToolBar->addAction("Start");
    m_stop = ui->mainToolBar->addAction("Stop");
    m_clear = ui->mainToolBar->addAction("Clear");
    ui->mainToolBar->addSeparator();
    m_closePlotsAction = ui->mainToolBar->addAction("Close Plots");
    m_recordUbloxAction = ui->mainToolBar->addAction("Record u-blox");
    m_recordUbloxAction->setCheckable(true);
    connect(m_recordUbloxAction, &QAction::toggled, this, &MainWindow::toggleUbloxRecording);
    ui->mainToolBar->addSeparator();
    ui->mainToolBar->addAction(m_telecommandDockWidget->toggleViewAction());
    ui->mainToolBar->addAction(m_mapDockWidget->toggleViewAction());
    ui->mainToolBar->addAction(m_altitudeDockWidget->toggleViewAction());
    ui->mainToolBar->addAction(m_DOPDockWidget->toggleViewAction());
    ui->mainToolBar->addAction(m_acquisitionDockWidget->toggleViewAction()); 
    ui->mainToolBar->addAction(m_acqHeatmapDockWidget->toggleViewAction());
    ui->mainToolBar->addAction(m_acqSurfaceDockWidget->toggleViewAction());

    m_start->setEnabled(false);
    m_stop->setEnabled(true);
    m_clear->setEnabled(false);
    connect(m_start, &QAction::triggered, this, &MainWindow::toggleCapture);
    connect(m_stop, &QAction::triggered, this, &MainWindow::toggleCapture);
    connect(m_clear, &QAction::triggered, this, &MainWindow::clearEntries);
    connect(m_closePlotsAction, &QAction::triggered, this, &MainWindow::closePlots);

    // Model.
    m_model = new ChannelTableModel(SETTINGS_FILE_NAME);

    // QTableView.
    // Tie the model to the view.
    ui->tableView->setModel(m_model);
    ui->tableView->setShowGrid(false);
    ui->tableView->verticalHeader()->hide();
    ui->tableView->horizontalHeader()->setStretchLastSection(true);
    ui->tableView->setItemDelegateForColumn(5, new ConstellationDelegate());
    ui->tableView->setItemDelegateForColumn(6, new Cn0Delegate());
    ui->tableView->setItemDelegateForColumn(7, new DopplerDelegate());
    ui->tableView->setItemDelegateForColumn(9, new LedDelegate());
    // ui->tableView->setAlternatingRowColors(true);
    // ui->tableView->setSelectionBehavior(QTableView::SelectRows);

    // Sockets.
    m_socketGnssSynchro = new QUdpSocket(this);
    m_socketMonitorPvt = new QUdpSocket(this);
    m_socketAcquisition = new QUdpSocket(this); 
    m_socketAcqGrid = new QUdpSocket(this);
    m_acqGridAssembler = new AcqGridAssembler(this);

    // Connect Signals & Slots.
    connect(m_socketGnssSynchro, &QUdpSocket::readyRead, this, &MainWindow::receiveGnssSynchro);
    connect(m_socketMonitorPvt, &QUdpSocket::readyRead, this, &MainWindow::receiveMonitorPvt);
    connect(m_socketAcquisition, &QUdpSocket::readyRead, this, &MainWindow::receiveAcquisition); 
    connect(m_socketAcqGrid, &QUdpSocket::readyRead, this, &MainWindow::receiveAcqGrid);

    connect(qApp, &QApplication::aboutToQuit, this, &MainWindow::quit);
    connect(ui->tableView, &QTableView::clicked, this, &MainWindow::expandPlot);
    connect(ui->actionAbout, &QAction::triggered, this, &MainWindow::about);
    connect(ui->actionAboutQt, &QAction::triggered, qApp, &QApplication::aboutQt);

    // Step 4 check: find the max cell in the received frame and compare it with what gnss-sdr reported.
    /*
    connect(m_acqGridAssembler, &AcqGridAssembler::frameReady, this, [this](const AcqGridFrame &f) {
        const auto it = std::max_element(f.magnitude.begin(), f.magnitude.end());
        const auto idx = static_cast<unsigned>(std::distance(f.magnitude.begin(), it));
        const unsigned row = idx / f.num_delays;
        const unsigned col = idx % f.num_delays;
        qDebug() << "grid" << f.search_id << "ch" << f.channel_id << "PRN" << f.prn
                 << "t" << f.time_s << "size" << f.num_rows << "x" << f.num_delays
                 << "| sent peak" << f.peak_delay_index << f.peak_doppler_hz
                 << "| found peak" << col * f.delay_decimation << f.doppler_min_hz + row * f.doppler_step_hz
                 << "| stat" << f.test_statistic << "thr" << f.threshold
                 << "| dropped" << m_acqGridAssembler->droppedFrames();
    });*/

    // Step 5 replaces this with the heatmap widget.
    connect(m_acqGridAssembler, &AcqGridAssembler::frameReady, m_acqHeatmapWidget, &AcqHeatmapWidget::setFrame);
    connect(m_acqGridAssembler, &AcqGridAssembler::frameReady, m_acqSurfaceWidget, &AcqSurfaceWidget::setFrame);


    // Load settings from last session.
    loadSettings();
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::closeEvent(QCloseEvent *event)
{
    deletePlots();

    QMainWindow::closeEvent(event);
}

void MainWindow::updateChart(QtCharts::QChart *chart, QtCharts::QXYSeries *series, const QModelIndex &index)
{
    QPointF p;
    QVector<QPointF> points;

    double min_x = std::numeric_limits<double>::max();
    double max_x = -std::numeric_limits<double>::max();

    double min_y = std::numeric_limits<double>::max();
    double max_y = -std::numeric_limits<double>::max();

    QList<QVariant> var = index.data(Qt::DisplayRole).toList();
    for (int i = 0; i < var.size(); i++)
    {
        p = var.at(i).toPointF();
        points << p;

        min_x = std::min(min_x, p.x());
        min_y = std::min(min_y, p.y());

        max_x = std::max(max_x, p.x());
        max_y = std::max(max_y, p.y());
    }

    series->replace(points);

    chart->axes(Qt::Horizontal).back()->setRange(min_x, max_x);
    chart->axes(Qt::Vertical).back()->setRange(min_y, max_y);
}

void MainWindow::toggleCapture()
{
    if (m_start->isEnabled())
    {
        m_start->setEnabled(false);
        m_stop->setEnabled(true);
    }
    else
    {
        m_start->setEnabled(true);
        m_stop->setEnabled(false);
    }
}

void MainWindow::receiveGnssSynchro()
{
    bool newData = false;
    while (m_socketGnssSynchro->hasPendingDatagrams())
    {
        newData = true;
        QNetworkDatagram datagram = m_socketGnssSynchro->receiveDatagram();
        m_stocks = readGnssSynchro(datagram.data().data(), datagram.data().size());

        if (m_stop->isEnabled())
        {
            m_model->populateChannels(&m_stocks);
            m_clear->setEnabled(true);
        }
    }
    if (newData && !m_updateTimer.isActive())
    {
        m_updateTimer.start();
    }
}

void MainWindow::receiveMonitorPvt()
{
    while (m_socketMonitorPvt->hasPendingDatagrams())
    {
        QNetworkDatagram datagram = m_socketMonitorPvt->receiveDatagram();
        m_monitorPvt =
            readMonitorPvt(datagram.data().data(), datagram.data().size());

        if (m_stop->isEnabled())
        {
            m_monitorPvtWrapper->addMonitorPvt(m_monitorPvt);
            // clear->setEnabled(true);
        }
    }
}

void MainWindow::receiveAcquisition()
{
    bool newData = false;
    while (m_socketAcquisition->hasPendingDatagrams())
    {
        QNetworkDatagram datagram = m_socketAcquisition->receiveDatagram();
        if (!m_acquisition.ParseFromArray(datagram.data().constData(), datagram.data().size()))
        {
            qDebug() << "Failed to parse acquisition datagram";
            continue;
        }
        if (!m_stop->isEnabled())
        {
            continue;  // capture is paused
        }
        for (int i = 0; i < m_acquisition.observable_size(); i++)
        {
            const gnss_sdr::GnssSynchro &obs = m_acquisition.observable(i);
            if (obs.fs() == 0)
            {
                continue;
            }
            const double t = static_cast<double>(obs.acq_samplestamp_samples()) / obs.fs();
            m_acquisitionWidget->addData(obs.channel_id(), obs.prn(), t, obs.acq_delay_samples(), obs.acq_doppler_hz());
            newData = true;
        }
    }
    if (newData)
    {
        m_clear->setEnabled(true);
        if (!m_updateTimer.isActive())
        {
            m_updateTimer.start();
        }
    }
}

void MainWindow::receiveAcqGrid()
{
    while (m_socketAcqGrid->hasPendingDatagrams())
    {
        QNetworkDatagram datagram = m_socketAcqGrid->receiveDatagram();
        if (!m_acqGridRow.ParseFromArray(datagram.data().constData(), datagram.data().size()))
        {
            qDebug() << "Failed to parse acq grid datagram";
            continue;
        }
        if (m_stop->isEnabled())
        {
            m_acqGridAssembler->addRow(m_acqGridRow);
        }
    }
}

void MainWindow::clearEntries()
{
    m_model->clearChannels();
    m_model->update();

    m_altitudeWidget->clear();
    m_DOPWidget->clear();
    m_acquisitionWidget->clear(); 
    m_acqHeatmapWidget->clear(); 
    m_acqSurfaceWidget->clear();
    m_ubloxTrack->clearData(); 

    m_clear->setEnabled(false);
}

void MainWindow::quit() { saveSettings(); }

gnss_sdr::Observables MainWindow::readGnssSynchro(char buff[], int bytes)
{
    try
    {
        std::string data(buff, bytes);
        m_stocks.ParseFromString(data);
    }
    catch (std::exception &e)
    {
        qDebug() << e.what();
    }

    return m_stocks;
}

gnss_sdr::MonitorPvt MainWindow::readMonitorPvt(char buff[], int bytes)
{
    try
    {
        std::string data(buff, bytes);
        m_monitorPvt.ParseFromString(data);
    }
    catch (std::exception &e)
    {
        qDebug() << e.what();
    }

    return m_monitorPvt;
}

void MainWindow::saveSettings()
{
    m_settings.beginGroup("Main_Window");
    m_settings.setValue("pos", pos());
    m_settings.setValue("size", size());
    m_settings.endGroup();

    m_settings.beginGroup("tableView");
    m_settings.beginWriteArray("column");
    for (int i = 0; i < m_model->getColumns(); i++)
    {
        m_settings.setArrayIndex(i);
        m_settings.setValue("width", ui->tableView->columnWidth(i));
    }
    m_settings.endArray();
    m_settings.endGroup();

    qDebug() << "Settings Saved";
}

void MainWindow::loadSettings()
{
    m_settings.beginGroup("Main_Window");
    move(m_settings.value("pos", QPoint(0, 0)).toPoint());
    resize(m_settings.value("size", QSize(1400, 600)).toSize());
    m_settings.endGroup();

    m_settings.beginGroup("tableView");
    m_settings.beginReadArray("column");
    for (int i = 0; i < m_model->getColumns(); i++)
    {
        m_settings.setArrayIndex(i);
        ui->tableView->setColumnWidth(i, m_settings.value("width", 100).toInt());
    }
    m_settings.endArray();
    m_settings.endGroup();

    setPort();

    qDebug() << "Settings Loaded";
}

void MainWindow::startUblox()
{
    m_settings.beginGroup("Ublox");
    const QString port = m_settings.value("port", "/dev/ttyACM0").toString();
    m_settings.endGroup();

    if (port.isEmpty())
        {
            m_ubloxReceiver->stop();
            qDebug() << "u-blox: disabled (no port set)";
            return;
        }
    m_ubloxReceiver->start(port);
}

void MainWindow::toggleUbloxRecording(bool on)
{
    if (!on)
        {
            const QString file = m_ubloxLogger->fileName();
            const qint64 bytes = m_ubloxLogger->bytesWritten();
            m_ubloxLogger->stop();
            statusBar()->showMessage(QString("u-blox recording saved: %1 (%2 kB)")
                                         .arg(file).arg(bytes / 1024.0, 0, 'f', 1));
            return;
        }

    m_settings.beginGroup("Ublox");
    const QString dir = m_settings.value("log_dir", QString(GNSS_SDR_MONITOR_SOURCE_DIR) + "/logs/ubxLogs").toString();
    m_settings.endGroup();

    if (!m_ubloxLogger->start(dir))
        {
            statusBar()->showMessage("u-blox recording failed: " + m_ubloxLogger->errorString());
            const QSignalBlocker blocker(m_recordUbloxAction);  // uncheck without re-entering this slot
            m_recordUbloxAction->setChecked(false);
            return;
        }
    statusBar()->showMessage("Recording u-blox to " + m_ubloxLogger->fileName());
}


void MainWindow::showPreferences()
{
    PreferencesDialog *preferences = new PreferencesDialog(this, SETTINGS_FILE_NAME);
    connect(preferences, &PreferencesDialog::accepted, m_model,
        &ChannelTableModel::setBufferSize);
    connect(preferences, &PreferencesDialog::accepted, this,
        &MainWindow::setPort);
    connect(preferences, &PreferencesDialog::accepted, this,
        &MainWindow::loadMap);
    connect(preferences, &PreferencesDialog::accepted, this, 
        &MainWindow::startUblox);
    preferences->exec();
}

// Map tiles: the Thunderforest API key is read from a separate key file so that
// settings .conf files never contain the secret and can be committed safely.
// Lookup order: THUNDERFOREST_API_KEY env var, then the file set in Preferences,
// then the default file. With no key the map falls back to Esri (no key needed).
QString MainWindow::readMapApiKey()
{
    const QString envKey = qEnvironmentVariable("THUNDERFOREST_API_KEY").trimmed();
    if (!envKey.isEmpty())
        {
            return envKey;
        }

    m_settings.beginGroup("Preferences_Dialog");
    QString keyFile = m_settings.value("map_api_key_file", PreferencesDialog::defaultMapApiKeyFile()).toString();
    m_settings.endGroup();
    if (keyFile.startsWith("~/"))
        {
            keyFile = QDir::homePath() + keyFile.mid(1);
        }

    QFile file(keyFile);
    if (keyFile.isEmpty() || !file.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            qDebug() << "No map API key found (looked in" << keyFile << "), using Esri map tiles.";
            return QString();
        }
    const QString key = QString::fromUtf8(file.readAll()).trimmed();
    if (key.isEmpty())
        {
            qDebug() << "Map API key file" << keyFile << "is empty, using Esri map tiles.";
        }
    return key;
}

// Writes a Qt OSM-plugin provider file for Thunderforest Atlas with the key embedded,
// in a private (0700) directory under the user's cache. Returns a file:// URL to the
// directory, which is what osm.mapping.providersrepository.address expects.
QString MainWindow::writeMapProvidersRepository(const QString &apiKey)
{
    const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/gnss-sdr-monitor/map_providers";
    if (!QDir().mkpath(dirPath))
        {
            return QString();
        }
    QFile::setPermissions(dirPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

    QJsonObject provider;
    provider["UrlTemplate"] = "https://tile.thunderforest.com/atlas/%z/%x/%y.png?apikey=" + apiKey;
    provider["ImageFormat"] = "png";
    provider["QImageFormat"] = "Indexed8";
    provider["ID"] = "thf-atlas-key";
    provider["MaximumZoomLevel"] = 22;
    provider["MapCopyRight"] = "<a href='https://www.thunderforest.com/'>Thunderforest</a>";
    provider["DataCopyRight"] = "<a href='https://www.openstreetmap.org/copyright'>OpenStreetMap</a> contributors";

    QFile file(dirPath + "/street");
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            return QString();
        }
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    file.write(QJsonDocument(provider).toJson());
    file.close();

    return QUrl::fromLocalFile(dirPath + "/").toString();
}

void MainWindow::loadMap()
{
    const QString apiKey = readMapApiKey();
    const QString repository = apiKey.isEmpty() ? QString() : writeMapProvidersRepository(apiKey);
    const QString tileCache = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/gnss-sdr-monitor/tiles";

    // The map plugin is fixed once created, so reload the QML to apply a new key.
    m_mapWidget->setSource(QUrl());
    m_mapWidget->engine()->clearComponentCache();
    m_mapWidget->rootContext()->setContextProperty("mapProvidersRepository", repository);
    m_mapWidget->rootContext()->setContextProperty("mapTileCacheDirectory", tileCache);
    m_mapWidget->setSource(QUrl(QStringLiteral("qrc:/qml/main.qml")));
}

void MainWindow::setPort()
{
    m_settings.beginGroup("Preferences_Dialog");
    m_portGnssSynchro = m_settings.value("port_gnss_synchro", 1112).toInt();
    m_portMonitorPvt = m_settings.value("port_monitor_pvt", 1111).toInt();
    m_portAcquisition = m_settings.value("port_acquisition", 1235).toInt(); 
    m_portAcqGrid = m_settings.value("port_acq_grid", 1236).toInt();
    m_settings.endGroup();

    m_socketGnssSynchro->disconnectFromHost();
    m_socketGnssSynchro->bind(QHostAddress::Any, m_portGnssSynchro);
    m_socketMonitorPvt->bind(QHostAddress::Any, m_portMonitorPvt);
    m_socketAcquisition->bind(QHostAddress::Any, m_portAcquisition); 
    m_socketAcqGrid->bind(QHostAddress::Any, m_portAcqGrid);
}

void MainWindow::expandPlot(const QModelIndex &index)
{
    qDebug() << index;

    int channel_id = m_model->getChannelId(index.row());

    QChartView *chartView = nullptr;

    if (index.column() == 5)  // Constellation
    {
        if (m_plotsConstellation.find(index.row()) == m_plotsConstellation.end())
        {
            QChart *chart = new QChart();  // has no parent!
            chart->setTitle("Constellation CH " + QString::number(channel_id));
            chart->legend()->hide();

            QScatterSeries *series = new QScatterSeries(chart);
            series->setMarkerSize(8);
            chart->addSeries(series);
            chart->createDefaultAxes();
            chart->axes(Qt::Horizontal).back()->setTitleText("I prompt");
            chart->axes(Qt::Vertical).back()->setTitleText("Q prompt");
            chart->layout()->setContentsMargins(0, 0, 0, 0);
            chart->setContentsMargins(-18, -18, -14, -16);

            chartView = new QChartView(chart);
            chartView->setRenderHint(QPainter::Antialiasing);
            chartView->setContentsMargins(0, 0, 0, 0);

            // Draw chart now.
            updateChart(chart, series, index);

            // Delete the chartView object when MainWindow is closed.
            connect(this, &QMainWindow::destroyed, chartView, &QObject::deleteLater);

            // Remove element from map when chartView widget is closed.
            connect(chartView, &QObject::destroyed,
                [this, index]() { m_plotsConstellation.erase(index.row()); });

            // Update chart on timer timeout.
            connect(&m_updateTimer, &QTimer::timeout, chart, [this, chart, series, index]() {
                updateChart(chart, series, index);
            });

            m_plotsConstellation[index.row()] = chartView;
        }
        else
        {
            chartView = m_plotsConstellation.at(index.row());
        }
    }
    else if (index.column() == 6)  // CN0
    {
        if (m_plotsCn0.find(index.row()) == m_plotsCn0.end())
        {
            QChart *chart = new QChart();  // has no parent!
            chart->setTitle("CN0 CH " + QString::number(channel_id));
            chart->legend()->hide();

            QLineSeries *series = new QLineSeries(chart);
            chart->addSeries(series);
            chart->createDefaultAxes();
            chart->axes(Qt::Horizontal).back()->setTitleText("TOW [s]");
            chart->axes(Qt::Vertical).back()->setTitleText("C/N0 [db-Hz]");
            chart->layout()->setContentsMargins(0, 0, 0, 0);
            chart->setContentsMargins(-18, -18, -14, -16);

            chartView = new QChartView(chart);
            chartView->setRenderHint(QPainter::Antialiasing);
            chartView->setContentsMargins(0, 0, 0, 0);

            // Draw chart now.
            updateChart(chart, series, index);

            // Delete the chartView object when MainWindow is closed.
            connect(this, &QMainWindow::destroyed, chartView, &QObject::deleteLater);

            // Remove element from map when chartView widget is closed.
            connect(chartView, &QObject::destroyed,
                [this, index]() { m_plotsCn0.erase(index.row()); });

            // Update chart on timer timeout.
            connect(&m_updateTimer, &QTimer::timeout, chart, [this, chart, series, index]() {
                updateChart(chart, series, index);
            });

            m_plotsCn0[index.row()] = chartView;
        }
        else
        {
            chartView = m_plotsCn0.at(index.row());
        }
    }
    else if (index.column() == 7)  // Doppler
    {
        if (m_plotsDoppler.find(index.row()) == m_plotsDoppler.end())
        {
            QChart *chart = new QChart();  // has no parent!
            chart->setTitle("Doppler CH " + QString::number(channel_id));
            chart->legend()->hide();

            QLineSeries *series = new QLineSeries(chart);
            chart->addSeries(series);
            chart->createDefaultAxes();
            chart->axes(Qt::Horizontal).back()->setTitleText("TOW [s]");
            chart->axes(Qt::Vertical).back()->setTitleText("Doppler [Hz]");
            chart->layout()->setContentsMargins(0, 0, 0, 0);
            chart->setContentsMargins(-18, -18, -14, -16);

            chartView = new QChartView(chart);
            chartView->setRenderHint(QPainter::Antialiasing);
            chartView->setContentsMargins(0, 0, 0, 0);

            // Draw chart now.
            updateChart(chart, series, index);

            // Delete the chartView object when MainWindow is closed.
            connect(this, &QMainWindow::destroyed, chartView, &QObject::deleteLater);

            // Remove element from map when chartView widget is closed.
            connect(chartView, &QObject::destroyed,
                [this, index]() { m_plotsDoppler.erase(index.row()); });

            // Update chart on timer timeout.
            connect(&m_updateTimer, &QTimer::timeout, chart, [this, chart, series, index]() {
                updateChart(chart, series, index);
            });

            m_plotsDoppler[index.row()] = chartView;
        }
        else
        {
            chartView = m_plotsDoppler.at(index.row());
        }
    }

    if (!chartView)  // Equivalent to: if (chartView == nullptr)
    {
        return;
    }

    chartView->resize(400, 180);
    chartView->show();
}

void MainWindow::closePlots()
{
    for (auto const &ch : m_plotsConstellation)
    {
        auto const &chartView = ch.second;
        chartView->close();
    }

    for (auto const &ch : m_plotsCn0)
    {
        auto const &chartView = ch.second;
        chartView->close();
    }

    for (auto const &ch : m_plotsDoppler)
    {
        auto const &chartView = ch.second;
        chartView->close();
    }
}

void MainWindow::deletePlots()
{
    for (auto const &ch : m_plotsConstellation)
    {
        auto const &chartView = ch.second;
        chartView->deleteLater();
    }
    m_plotsConstellation.clear();

    for (auto const &ch : m_plotsCn0)
    {
        auto const &chartView = ch.second;
        chartView->deleteLater();
    }
    m_plotsCn0.clear();

    for (auto const &ch : m_plotsDoppler)
    {
        auto const &chartView = ch.second;
        chartView->deleteLater();
    }
    m_plotsDoppler.clear();
}

void MainWindow::about()
{
    const QString text =
        "<h3>gnss-sdr-monitor</h3>"
        "A graphical user interface to monitor the GNSS-SDR status in real time."
        "<p>Written by Álvaro Cebrián Juan and licensed under GNU GPLv3 license.</p>"
        "<p>Report bugs and suggestions to acebrianjuan@gmail.com</p>";

    QMessageBox::about(this, "About gnss-sdr-monitor", text);
}
