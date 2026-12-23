// 临时验证程序：证明 PSM 描述符负载被正确消费、后续字段不再错位
// 仅用于本次改动的验证，不属于工程源码
#include "PSStream.h"
#include <QByteArray>
#include <cstdio>
#include <exception>

static int g_fail = 0;

static void check(bool ok, const char* what)
{
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

// 依次解析 PS -> SYS -> PSM，返回是否成功
static bool parseThroughPSM(const QByteArray& pkt, PSMHeader& out, int* psmLen)
{
    PSStream s(pkt);
    try {
        s.readPSHeader();
        s.readSYSHeader();
        out = s.readPSMHeader();
        if (psmLen) *psmLen = s.psm_header_len;
        return s.psm_header_len > 0;
    } catch (const std::exception& e) {
        printf("  threw: %s\n", e.what());
        return false;
    }
}

static QByteArray pkt(const char* psmHex)
{
    const char* ps  = "000001ba440004000401003a9bf8";   // 14B, pack_stuffing_length=0
    const char* sys = "000001bb0000e17fe0e800c0";       // 12B, 无 stream entry
    return QByteArray::fromHex(QByteArray(ps) + sys + "000001bc" + psmHex);
}

int main()
{
    // 1) 偶数长度 program descriptor: [tag=02 len=04 data=AABBCCDD]
    {
        PSMHeader h; int len = 0;
        QByteArray p = pkt("0012e1ff00060204aabbccdd00081be0000090c0000012345678");
        printf("Case A (even program descriptor, P=6):\n");
        bool ok = parseThroughPSM(p, h, &len);
        check(ok, "PSM parsed");
        check(h.program_descriptors.size() == 1, "exactly 1 program descriptor (old code: 3 phantom)");
        check(h.program_descriptors.size() == 1 && h.program_descriptors[0].descriptor_tag == 0x02, "tag=0x02");
        check(h.program_descriptors.size() == 1 && h.program_descriptors[0].descriptor_length == 0x04, "length=0x04");
        check(h.program_descriptors.size() == 1 && h.program_descriptors[0].data.size() == 4 &&
              h.program_descriptors[0].data[0] == 0xaa && h.program_descriptors[0].data[3] == 0xdd, "payload=AABBCCDD consumed");
        check(h.elementary_stream_map_length == 8, "es_map_length=8 (correctly aligned)");
        check(h.elementary_streams.size() == 2, "2 elementary streams");
        check(h.crc == 0x12345678u, "crc=0x12345678 (proves no drift)");
    }

    // 2) 奇数长度 program descriptor: [tag=02 len=03 data=AABBCC]
    //    老代码 info/2=2 个描述符只吃 4 字节，剩 1 字节把 es_map_length 顶偏 -> 后续全崩
    {
        PSMHeader h; int len = 0;
        QByteArray p = pkt("0011e1ff00050203aabbcc00081be0000090c0000012345678");
        printf("\nCase B (odd program descriptor, P=5):\n");
        bool ok = parseThroughPSM(p, h, &len);
        check(ok, "PSM parsed");
        check(h.program_descriptors.size() == 1, "exactly 1 program descriptor (old code: 2 wrong)");
        check(h.program_descriptors.size() == 1 && h.program_descriptors[0].descriptor_length == 0x03 &&
              h.program_descriptors[0].data.size() == 3 && h.program_descriptors[0].data[2] == 0xcc, "length=0x03 payload=AABBCC");
        check(h.elementary_stream_map_length == 8, "es_map_length=8 (old code: 0xcc00)");
        check(h.elementary_streams.size() == 2, "2 elementary streams (old code: misparse/throw)");
        check(h.crc == 0x12345678u, "crc=0x12345678 (old code: wrong)");
    }

    // 3) elementary stream 内部带描述符: ES1 info_len=4 [tag=22 len=02 data=1122]
    {
        PSMHeader h; int len = 0;
        QByteArray p = pkt("0020e1ff0000000c1be000042202112203c0000012345678");
        printf("\nCase C (ES-internal descriptor):\n");
        bool ok = parseThroughPSM(p, h, &len);
        check(ok, "PSM parsed");
        check(h.program_descriptors.empty(), "no program descriptors");
        check(h.elementary_streams.size() == 2, "2 elementary streams");
        check(h.elementary_streams.size() == 2 && h.elementary_streams[0].descriptors.size() == 1,
              "ES1 has exactly 1 descriptor (old code: 2 phantom)");
        check(h.elementary_streams.size() == 2 &&
              h.elementary_streams[0].descriptors[0].descriptor_tag == 0x22 &&
              h.elementary_streams[0].descriptors[0].data.size() == 2 &&
              h.elementary_streams[0].descriptors[0].data[0] == 0x11, "ES1 descriptor tag=0x22 payload=1122");
        check(h.elementary_streams.size() == 2 && h.elementary_streams[1].descriptors.empty(),
              "ES2 has no descriptors");
        check(h.crc == 0x12345678u, "crc=0x12345678");
    }

    // 4) 无描述符的普通 PSM（回归：不应破坏既有行为）
    {
        PSMHeader h; int len = 0;
        QByteArray p = pkt("0012e1ff000000081be0000090c0000012345678");
        printf("\nCase D (no descriptors, regression):\n");
        bool ok = parseThroughPSM(p, h, &len);
        check(ok, "PSM parsed");
        check(h.program_descriptors.empty() && h.elementary_streams.size() == 2, "2 streams, 0 descriptors");
        check(h.crc == 0x12345678u, "crc=0x12345678");
    }

    printf("\n==== %s (%d failures) ====\n", g_fail == 0 ? "ALL PASS" : "SOME FAILED", g_fail);
    return g_fail == 0 ? 0 : 1;
}
