#ifndef GNSS_SDR_MONITOR_UBLOX_RECEIVER_H_
#define GNSS_SDR_MONITOR_UBLOX_RECEIVER_H_

#include "ubx_parser.h"
#include <QObject>
#include <QSerialPort>
#include <QString>
#include <QTimer>

// Reads a u-blox receiver over a serial/USB port, enables UBX-NAV-PVT output,
// and emits each decoded navigation solution. Reconnects if the device is unplugged.
class UbloxReceiver : public QObject
{
    Q_OBJECT

public:
    explicit UbloxReceiver(QObject *parent = nullptr);
    void start(const QString &portName);
    void stop();
    bool isOpen() const { return m_port.isOpen(); }

signals:
    void bytesReceived(const QByteArray &data); // every chunk read, before parsing (for raw logging)
    void navPvtReceived(const UbxNavPvt &pvt);
    void rawxReceived(const UbxRawx &rawx); 
    void statusChanged(const QString &status);

private slots:
    void tryOpen();
    void onReadyRead();
    void onError(QSerialPort::SerialPortError error);

private:
    void enableMessages();

    QSerialPort m_port;
    QTimer m_retryTimer;
    QString m_portName;
    UbxParser m_parser;
};

#endif  // GNSS_SDR_MONITOR_UBLOX_RECEIVER_H_
