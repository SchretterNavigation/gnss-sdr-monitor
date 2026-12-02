#ifndef GNSS_SDR_MONITOR_UBLOX_TRACK_H_
#define GNSS_SDR_MONITOR_UBLOX_TRACK_H_

#include "ubx_parser.h"
#include <boost/circular_buffer.hpp>
#include <QGeoCoordinate>
#include <QObject>
#include <QString>
#include <QVariant>

// Map-facing model of the u-blox track: keeps a history of good fixes and
// exposes it to QML the same way MonitorPvtWrapper does for gnss-sdr.
class UbloxTrack : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariant position READ position NOTIFY dataChanged)
    Q_PROPERTY(QVariantList path READ path NOTIFY dataChanged)
    Q_PROPERTY(bool hasFix READ hasFix NOTIFY statusChanged)
    Q_PROPERTY(QString fixText READ fixText NOTIFY statusChanged)
    Q_PROPERTY(double hAcc READ hAcc NOTIFY dataChanged)

public:
    explicit UbloxTrack(QObject *parent = nullptr);

    QVariant position() const;
    QVariantList path() const;
    bool hasFix() const { return m_hasFix; }
    QString fixText() const { return m_fixText; }
    double hAcc() const { return m_hAcc; }

signals:
    void dataChanged();    // a point was added, or the track was cleared
    void statusChanged();  // fix state or fix text changed

public slots:
    void addNavPvt(const UbxNavPvt &pvt);
    void clearData();

private:
    static bool isGoodFix(const UbxNavPvt &pvt);

    boost::circular_buffer<QGeoCoordinate> m_path;
    bool m_hasFix = false;
    QString m_fixText = "no data";
    double m_hAcc = 0.0; // horizontal accuracy of the latest accepted fix [m]
};

#endif  // GNSS_SDR_MONITOR_UBLOX_TRACK_H_
