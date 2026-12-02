#ifndef GNSS_SDR_MONITOR_UBX_PARSER_H_
#define GNSS_SDR_MONITOR_UBX_PARSER_H_

#include <cstddef>
#include <cstdint>
#include <vector>

// Decoded UBX-NAV-PVT (class 0x01, id 0x07): the receiver's navigation solution
struct UbxNavPvt
{
    uint32_t itow_ms = 0;      // GPS time of week of the navigation epoch [ms]
    uint8_t fix_type = 0;      // 0 none, 1 DR only, 2 2D, 3 3D, 4 GNSS+DR, 5 time only
    bool gnss_fix_ok = false;  // flags bit 0: fix is within DOP/accuracy masks
    uint8_t num_sv = 0;        // satellites used in the solution
    double lon_deg = 0.0;
    double lat_deg = 0.0;
    double height_m = 0.0;     // height above the ellipsoid
    double h_acc_m = 0.0;      // horizontal accuracy estimate
};

// Byte-stream parser: feed raw serial bytes in chunks of any size. It finds UBX
// frames, checks them, and decodes the messages it knows. Non-UBX bytes
// (e.g. interleaved NMEA) are skipped.
class UbxParser
{
public:
    std::vector<UbxNavPvt> feed(const uint8_t *data, size_t len);
    uint64_t badChecksums() const { return m_badChecksums; }

private:
    void handleFrame(uint8_t msg_class, uint8_t msg_id, const uint8_t *payload,
                     size_t payload_len, std::vector<UbxNavPvt> &out);

    std::vector<uint8_t> m_buf;  // bytes received but not yet consumed
    uint64_t m_badChecksums = 0;
};

#endif  // GNSS_SDR_MONITOR_UBX_PARSER_H_
