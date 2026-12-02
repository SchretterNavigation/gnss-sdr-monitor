#include "ubx_parser.h"
#include <cstring>
#include <utility>

namespace
{
constexpr uint8_t kSync1 = 0xB5;
constexpr uint8_t kSync2 = 0x62;
constexpr size_t kHeaderLen = 6;      // sync(2) + class + id + length(2)
constexpr size_t kMaxPayload = 8192;  // RAWX can reach 16 + 32*255 = 8176 bytes
constexpr uint8_t kClassNav = 0x01;
constexpr uint8_t kIdNavPvt = 0x07;
constexpr size_t kNavPvtLen = 92;
constexpr uint8_t kClassRxm = 0x02;
constexpr uint8_t kIdRxmRawx = 0x15;
constexpr size_t kRawxHeaderLen = 16;
constexpr size_t kRawxMeasLen = 32;


// Little-endian field readers
uint32_t u4(const uint8_t *p)
{
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}
int32_t i4(const uint8_t *p) { return static_cast<int32_t>(u4(p)); }
uint16_t u2(const uint8_t *p)
{
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}
uint64_t u8(const uint8_t *p)
{
    return static_cast<uint64_t>(u4(p)) | (static_cast<uint64_t>(u4(p + 4)) << 32);
}
// IEEE-754 doubles/floats: assemble the bits, then memcpy (the safe way to reinterpret bits)
double r8(const uint8_t *p)
{
    const uint64_t bits = u8(p);
    double d;
    std::memcpy(&d, &bits, sizeof d);
    return d;
}
float r4(const uint8_t *p)
{
    const uint32_t bits = u4(p);
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

void decodeNavPvt(const uint8_t *payload, size_t payload_len, UbxParseResult &out)
{
    if (payload_len < kNavPvtLen)
        {
            return;
        }
    UbxNavPvt pvt;
    pvt.itow_ms = u4(payload + 0);
    pvt.fix_type = payload[20];
    pvt.gnss_fix_ok = (payload[21] & 0x01) != 0;
    pvt.num_sv = payload[23];
    pvt.lon_deg = i4(payload + 24) * 1e-7;
    pvt.lat_deg = i4(payload + 28) * 1e-7;
    pvt.height_m = i4(payload + 32) * 1e-3;
    pvt.h_acc_m = u4(payload + 40) * 1e-3;
    out.nav_pvt.push_back(pvt);
}

void decodeRawx(const uint8_t *payload, size_t payload_len, UbxParseResult &out)
{
    if (payload_len < kRawxHeaderLen)
        {
            return;
        }
    const size_t num_meas = payload[11];
    if (payload_len < kRawxHeaderLen + num_meas * kRawxMeasLen)
        {
            return;  // length doesn't match numMeas: don't read past the payload
        }

    UbxRawx rawx;
    rawx.rcv_tow_s = r8(payload + 0);
    rawx.week = u2(payload + 8);
    rawx.leap_s = static_cast<int8_t>(payload[10]);
    rawx.leap_valid = (payload[12] & 0x01) != 0;
    rawx.clk_reset = (payload[12] & 0x02) != 0;
    rawx.meas.reserve(num_meas);

    for (size_t i = 0; i < num_meas; i++)
        {
            const uint8_t *m = payload + kRawxHeaderLen + i * kRawxMeasLen;
            UbxRawxMeas meas;
            meas.pr_m = r8(m + 0);
            meas.cp_cycles = r8(m + 8);
            meas.doppler_hz = r4(m + 16);
            meas.gnss_id = m[20];
            meas.sv_id = m[21];
            meas.sig_id = m[22];
            meas.freq_id = m[23];
            meas.locktime_ms = u2(m + 24);
            meas.cno_dbhz = m[26];
            meas.pr_std_m = 0.01 * (1 << (m[27] & 0x0F));
            meas.cp_std_cycles = 0.004 * (m[28] & 0x0F);
            meas.do_std_hz = 0.002 * (1 << (m[29] & 0x0F));
            meas.pr_valid = (m[30] & 0x01) != 0;
            meas.cp_valid = (m[30] & 0x02) != 0;
            meas.half_cyc_resolved = (m[30] & 0x04) != 0;
            rawx.meas.push_back(meas);
        }
    out.rawx.push_back(std::move(rawx));
}
}

UbxParseResult UbxParser::feed(const uint8_t *data, size_t len)
{
    UbxParseResult out;
    m_buf.insert(m_buf.end(), data, data + len);

    size_t pos = 0;
    while (true)
    {
        // 1. Find the sync bytes
        while (pos + 1 < m_buf.size() && !(m_buf[pos] == kSync1 && m_buf[pos + 1] == kSync2))
            {
                pos++;
            }
        if (pos + kHeaderLen > m_buf.size())
            {
                break;  // header not complete yet
            }

        const uint8_t msg_class = m_buf[pos + 2];
        const uint8_t msg_id = m_buf[pos + 3];
        const size_t payload_len = static_cast<size_t>(m_buf[pos + 4]) |
                                   (static_cast<size_t>(m_buf[pos + 5]) << 8);
        if (payload_len > kMaxPayload)
            {
                pos++;  // false sync, search again from the next byte
                continue;
            }
        const size_t frame_len = kHeaderLen + payload_len + 2;
        if (pos + frame_len > m_buf.size())
            {
                break;  // wait for the rest of the frame
            }

        // 2. Fletcher-8 checksum over class, id, length and payload
        uint8_t ck_a = 0;
        uint8_t ck_b = 0;
        for (size_t i = pos + 2; i < pos + kHeaderLen + payload_len; i++)
            {
                ck_a += m_buf[i];
                ck_b += ck_a;
            }
        const size_t ck_pos = pos + kHeaderLen + payload_len;
        if (ck_a != m_buf[ck_pos] || ck_b != m_buf[ck_pos + 1])
            {
                m_badChecksums++;
                pos++;  // the real frame may start inside this one
                continue;
            }

        // 3. Valid frame: decode it and step past it
        handleFrame(msg_class, msg_id, m_buf.data() + pos + kHeaderLen, payload_len, out);
        pos += frame_len;
    }

    // Drop consumed bytes; keep any partial frame for the next call
    m_buf.erase(m_buf.begin(), m_buf.begin() + static_cast<std::ptrdiff_t>(pos));
    return out;
}

void UbxParser::handleFrame(uint8_t msg_class, uint8_t msg_id, const uint8_t *payload,
                            size_t payload_len, UbxParseResult &out)
{
    if (msg_class == kClassNav && msg_id == kIdNavPvt)
        {
            decodeNavPvt(payload, payload_len, out);
        }
    else if (msg_class == kClassRxm && msg_id == kIdRxmRawx)
        {
            decodeRawx(payload, payload_len, out);
        }
}
