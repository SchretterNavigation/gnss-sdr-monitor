#include "ublox_receiver.h"
#include <QByteArray>

namespace
{
constexpr int kRetryMs = 2000;

// Wrap a payload in a UBX frame: sync, class, id, length, payload, Fletcher-8 checksum
QByteArray ubxFrame(uint8_t msg_class, uint8_t msg_id, const QByteArray &payload)
{
    QByteArray f;
    f.append(static_cast<char>(0xB5));
    f.append(static_cast<char>(0x62));
    f.append(static_cast<char>(msg_class));
    f.append(static_cast<char>(msg_id));
    f.append(static_cast<char>(payload.size() & 0xFF));
    f.append(static_cast<char>((payload.size() >> 8) & 0xFF));
    f.append(payload);
    uint8_t ck_a = 0;
    uint8_t ck_b = 0;
    for (int i = 2; i < f.size(); i++)
        {
            ck_a += static_cast<uint8_t>(f[i]);
            ck_b += ck_a;
        }
    f.append(static_cast<char>(ck_a));
    f.append(static_cast<char>(ck_b));
    return f;
}
}  // namespace

UbloxReceiver::UbloxReceiver(QObject *parent) : QObject(parent)
{
    m_retryTimer.setInterval(kRetryMs);
    m_retryTimer.setSingleShot(true);
    connect(&m_retryTimer, &QTimer::timeout, this, &UbloxReceiver::tryOpen);
    connect(&m_port, &QSerialPort::readyRead, this, &UbloxReceiver::onReadyRead);
    connect(&m_port, &QSerialPort::errorOccurred, this, &UbloxReceiver::onError);
}

void UbloxReceiver::start(const QString &portName)
{
    stop();
    m_portName = portName;
    tryOpen();
}

void UbloxReceiver::stop()
{
    m_retryTimer.stop();
    if (m_port.isOpen())
        {
            m_port.close();
        }
}

void UbloxReceiver::tryOpen()
{
    m_port.setPortName(m_portName);
    if (!m_port.open(QIODevice::ReadWrite))
        {
            emit statusChanged(QString("u-blox: cannot open %1 (%2), retrying")
                                   .arg(m_portName, m_port.errorString()));
            m_retryTimer.start();
            return;
        }
    m_port.clear();  // discard bytes buffered before we opened
    emit statusChanged(QString("u-blox: connected on %1").arg(m_portName));
    enableMessages();
}

void UbloxReceiver::enableMessages()
{
    // CFG-VALSET (0x06 0x8A): version 0, layer RAM (0x01), 2 reserved bytes, then key/value pairs:
    //   CFG-MSGOUT-UBX_NAV_PVT_USB  = 0x20910009 -> 1 (every epoch)
    //   CFG-MSGOUT-UBX_RXM_RAWX_USB = 0x209102a7 -> 1 (every epoch)
    const QByteArray payload("\x00\x01\x00\x00"
                             "\x09\x00\x91\x20" "\x01"
                             "\xa7\x02\x91\x20" "\x01",
                             14);
    m_port.write(ubxFrame(0x06, 0x8A, payload));
}


void UbloxReceiver::onReadyRead()
{
    const QByteArray data = m_port.readAll();
    emit bytesReceived(data); 
    const UbxParseResult res = m_parser.feed(reinterpret_cast<const uint8_t *>(data.constData()),
                                             static_cast<size_t>(data.size()));
    for (const auto &pvt : res.nav_pvt)
        {
            emit navPvtReceived(pvt);
        }
    for (const auto &rawx : res.rawx)
        {
            emit rawxReceived(rawx);
        }
}


void UbloxReceiver::onError(QSerialPort::SerialPortError error)
{
    // Unplugging the device shows up as ResourceError on an open port.
    // Open failures are handled in tryOpen(), so ignore everything else here.
    if (error != QSerialPort::ResourceError || !m_port.isOpen())
        {
            return;
        }
    m_port.close();
    emit statusChanged(QString("u-blox: %1 lost, retrying").arg(m_portName));
    m_retryTimer.start();
}
