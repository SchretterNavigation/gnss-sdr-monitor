#include "ublox_track.h"

namespace
{
constexpr size_t kMaxPoints = 3600;  // 1 hour at the F9P's default 1 Hz

QString fixTypeName(uint8_t fix_type)
{
    switch (fix_type)
        {
        case 1:
            return "DR only";
        case 2:
            return "2D";
        case 3:
            return "3D";
        case 4:
            return "GNSS+DR";
        case 5:
            return "time only";
        default:
            return "no fix";
        }
}
}  // namespace

UbloxTrack::UbloxTrack(QObject *parent) : QObject(parent), m_path(kMaxPoints)
{
}

bool UbloxTrack::isGoodFix(const UbxNavPvt &pvt)
{
    // gnssFixOK: the fix passes the receiver's own DOP/accuracy masks.
    // fixType 3 (3D) or 4 (GNSS + dead reckoning) means a full position.
    return pvt.gnss_fix_ok && (pvt.fix_type == 3 || pvt.fix_type == 4);
}

void UbloxTrack::addNavPvt(const UbxNavPvt &pvt)
{
    const bool good = isGoodFix(pvt);
    QString text = QString("%1, %2 SV").arg(fixTypeName(pvt.fix_type)).arg(pvt.num_sv);
    if (good)
        {
            text += QString(", hAcc %1 m").arg(pvt.h_acc_m, 0, 'f', 2);
        }

    if (good != m_hasFix || text != m_fixText)
        {
            m_hasFix = good;
            m_fixText = text;
            emit statusChanged();
        }

    if (good)
        {
            m_path.push_back(QGeoCoordinate(pvt.lat_deg, pvt.lon_deg, pvt.height_m));
            m_hAcc = pvt.h_acc_m; 
            emit dataChanged();
        }
}

void UbloxTrack::clearData()
{
    m_path.clear();
    m_hAcc = 0.0; 
    emit dataChanged();
}

QVariant UbloxTrack::position() const
{
    return QVariant::fromValue(m_path.empty() ? QGeoCoordinate() : m_path.back());
}

QVariantList UbloxTrack::path() const
{
    QVariantList list;
    list.reserve(static_cast<int>(m_path.size()));
    for (const auto &c : m_path)
        {
            list << QVariant::fromValue(c);
        }
    return list;
}
