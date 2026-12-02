/*!
 * \file preferences_dialog.cpp
 * \brief Implementation of the preferences dialog of the gui.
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


#include "preferences_dialog.h"
#include "ui_preferences_dialog.h"
#include <QDebug>
#include <QDir>
#include <QFileDialog>
#include <QPushButton>
#include <QSettings>

PreferencesDialog::PreferencesDialog(QWidget *parent, QString settingsFileName) : QDialog(parent),
                                                        m_settings(settingsFileName, QSettings::NativeFormat),
                                                        ui(new Ui::PreferencesDialog)
{
    ui->setupUi(this);

    m_settings.beginGroup("Preferences_Dialog");
    ui->buffer_size_spinBox->setValue(m_settings.value("buffer_size", 1000).toInt());
    ui->port_gnss_synchro_spinBox->setValue(m_settings.value("port_gnss_synchro", 1112).toInt());
    ui->port_monitor_pvt_spinBox->setValue(m_settings.value("port_monitor_pvt", 1111).toInt());
    ui->map_api_key_file_lineEdit->setText(m_settings.value("map_api_key_file", defaultMapApiKeyFile()).toString());
    m_settings.endGroup();

    m_settings.beginGroup("Ublox");
    ui->ublox_port_lineEdit->setText(m_settings.value("port", "/dev/ttyACM0").toString());
    m_settings.endGroup();


    connect(this, &PreferencesDialog::accepted, this, &PreferencesDialog::onAccept);
    connect(ui->map_api_key_file_browseButton, &QPushButton::clicked, this, &PreferencesDialog::browseMapApiKeyFile);
}

QString PreferencesDialog::defaultMapApiKeyFile()
{
    return QDir::homePath() + "/.config/gnss-sdr-monitor/thunderforest.key";
}

void PreferencesDialog::browseMapApiKeyFile()
{
    QString start = ui->map_api_key_file_lineEdit->text();
    if (start.isEmpty())
        {
            start = defaultMapApiKeyFile();
        }
    const QString file = QFileDialog::getOpenFileName(this, "Select map API key file", start);
    if (!file.isEmpty())
        {
            ui->map_api_key_file_lineEdit->setText(file);
        }
}

PreferencesDialog::~PreferencesDialog()
{
    delete ui;
}

void PreferencesDialog::onAccept()
{
    m_settings.beginGroup("Preferences_Dialog");
    m_settings.setValue("buffer_size", ui->buffer_size_spinBox->value());
    m_settings.setValue("port_gnss_synchro", ui->port_gnss_synchro_spinBox->value());
    m_settings.setValue("port_monitor_pvt", ui->port_monitor_pvt_spinBox->value());
    m_settings.setValue("map_api_key_file", ui->map_api_key_file_lineEdit->text().trimmed());
    m_settings.endGroup();

    m_settings.beginGroup("Ublox");
    m_settings.setValue("port", ui->ublox_port_lineEdit->text().trimmed());
    m_settings.endGroup();

    qDebug() << "Preferences Saved";
}
