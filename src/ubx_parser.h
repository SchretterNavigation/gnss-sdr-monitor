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

// One satellite-signal measurement from UBX-RXM-RAWX
struct UbxRawxMeas
{
    double pr_m = 0.0;               // pseudorange [m]
    double cp_cycles = 0.0;          // accumulated carrier phase [cycles]
    float doppler_hz = 0.0F;         // Doppler [Hz]
    uint8_t gnss_id = 0;             // 0 GPS, 1 SBAS, 2 Galileo, 3 BeiDou, 5 QZSS, 6 GLONASS
    uint8_t sv_id = 0;
    uint8_t sig_id = 0;              // e.g. GPS: 0 L1 C/A, 3 L2 CL, 4 L2 CM; Galileo: 0 E1C, 1 E1B, 5 E5bI, 6 E5bQ
    uint8_t freq_id = 0;             // GLONASS frequency slot + 7
    uint16_t locktime_ms = 0;        // continuous carrier lock time (saturates at 64500)
    uint8_t cno_dbhz = 0;
    double pr_std_m = 0.0;
    double cp_std_cycles = 0.0;
    double do_std_hz = 0.0;
    bool pr_valid = false;           // trkStat bit 0
    bool cp_valid = false;           // trkStat bit 1
    bool half_cyc_resolved = false;  // trkStat bit 2
};

// UBX-RXM-RAWX (class 0x02, id 0x15): raw measurements for one receiver epoch
struct UbxRawx
{
    double rcv_tow_s = 0.0;   // receiver time of week of the measurements [s]
    uint16_t week = 0;        // GPS week
    int8_t leap_s = 0;        // GPS - UTC leap seconds
    bool leap_valid = false;  // recStat bit 0
    bool clk_reset = false;   // recStat bit 1: receiver clock was reset/jumped
    std::vector<UbxRawxMeas> meas;
};

// Everything decoded from one feed() call
struct UbxParseResult
{
    std::vector<UbxNavPvt> nav_pvt;
    std::vector<UbxRawx> rawx;
};


// Byte-stream parser: feed raw serial bytes in chunks of any size. It finds UBX
// frames, checks them, and decodes the messages it knows. Non-UBX bytes
// (e.g. interleaved NMEA) are skipped.
class UbxParser
{
public:
    UbxParseResult feed(const uint8_t *data, size_t len);
    uint64_t badChecksums() const { return m_badChecksums; }

private:
    void handleFrame(uint8_t msg_class, uint8_t msg_id, const uint8_t *payload,
                     size_t payload_len, UbxParseResult &out);

    std::vector<uint8_t> m_buf;  // bytes received but not yet consumed
    uint64_t m_badChecksums = 0;
};

#endif  // GNSS_SDR_MONITOR_UBX_PARSER_H_
