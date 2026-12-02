#ifndef GNSS_SDR_MONITOR_UBLOX_LOGGER_H_
#define GNSS_SDR_MONITOR_UBLOX_LOGGER_H_

#include <QByteArray>
#include <QFile>
#include <QObject>
#include <QString>

// Records the raw u-blox byte stream, exactly as received, to a .ubx file.
// Replay it through UbxParser, or convert it with RTKLIB (convbin -> RINEX).
class UbloxLogger : public QObject
{
    Q_OBJECT

public:
    explicit UbloxLogger(QObject *parent = nullptr);

    bool start(const QString &dir);  // false if the folder or file can't be created
    void stop();
    bool isRecording() const { return m_file.isOpen(); }
    QString fileName() const { return m_file.fileName(); }
    QString errorString() const { return m_error; }
    qint64 bytesWritten() const { return m_bytes; }

public slots:
    void write(const QByteArray &data);

private:
    QFile m_file;
    QString m_error;
    qint64 m_bytes = 0;
};

#endif  // GNSS_SDR_MONITOR_UBLOX_LOGGER_H_
