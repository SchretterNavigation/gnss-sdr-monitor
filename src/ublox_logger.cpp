#include "ublox_logger.h"
#include <QDateTime>
#include <QDir>

UbloxLogger::UbloxLogger(QObject *parent) : QObject(parent)
{
}

bool UbloxLogger::start(const QString &dir)
{
    stop();
    if (!QDir().mkpath(dir))
        {
            m_error = QString("cannot create folder %1").arg(dir);
            return false;
        }
    // UTC in the file name, to line up with GNSS time stamps (not local time)
    const QString name = QString("ublox_%1.ubx")
                             .arg(QDateTime::currentDateTimeUtc().toString("yyyyMMdd_HHmmss"));
    m_file.setFileName(QDir(dir).filePath(name));
    if (!m_file.open(QIODevice::WriteOnly))
        {
            m_error = m_file.errorString();
            return false;
        }
    m_bytes = 0;
    return true;
}

void UbloxLogger::stop()
{
    if (m_file.isOpen())
        {
            m_file.close();  // close() flushes
        }
}

void UbloxLogger::write(const QByteArray &data)
{
    if (!m_file.isOpen())
        {
            return;
        }
    m_bytes += m_file.write(data);
    m_file.flush();  // only ~1-2 kB/s, so flushing each chunk is cheap and keeps the data safe if the app crashes
}
