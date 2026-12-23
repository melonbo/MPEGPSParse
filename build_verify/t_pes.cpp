// 临时验证程序：证明一个 Pack 内的多个 PES 包能被全部解析（第 ④ 项）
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

// PS(14B) + SYS(12B) + PSM(无描述符) 头部，其后紧跟调用方拼接的 PES 数据
static QByteArray pkt(const char* pesHex)
{
    const char* ps  = "000001ba440004000401003a9bf8";               // 14B, pack_stuffing_length=0
    const char* sys = "000001bb0000e17fe0e800c0";                   // 12B, 无 stream entry
    const char* psm = "000001bc" "0012e1ff000000081be0000090c0000012345678"; // PSM, crc=0x12345678
    return QByteArray::fromHex(QByteArray(ps) + sys + psm + pesHex);
}

// 解析到 PSM 之后调用 readPESList
static std::vector<PESHeader> parsePES(const QByteArray& p, int* firstLen, PSStream* keep = nullptr)
{
    PSStream s(p);
    try {
        s.readPSHeader();
        s.readSYSHeader();
        s.readPSMHeader();
        std::vector<PESHeader> list = s.readPESList();
        if (firstLen) *firstLen = s.pes_header_len;
        if (keep) *keep = s;
        return list;
    } catch (const std::exception& e) {
        printf("  threw: %s\n", e.what());
        if (firstLen) *firstLen = -1;
        return {};
    }
}

int main()
{
    // 1) 两个有界 PES：应全部解析出 2 个
    //    PES1 id=C0 len=0x000b(11)->payload 3(a1a2a3), pes_header_len=14
    //    PES2 id=C0 len=0x000c(12)->payload 4(b1b2b3b4)
    {
        int fl = 0;
        QByteArray p = pkt("000001c0000b808005" "2100030001" "a1a2a3"
                           "000001c0000c808005" "2100030001" "b1b2b3b4");
        printf("Case 1 (two bounded PES):\n");
        std::vector<PESHeader> v = parsePES(p, &fl);
        check(v.size() == 2, "2 PES parsed (old code: only 1)");
        check(v.size() == 2 && v[0].stream_id == 0xC0 && v[1].stream_id == 0xC0, "both stream_id=0xC0");
        check(v.size() == 2 && v[0].data_size == 3, "PES1 data_size=3");
        check(v.size() == 2 && v[1].data_size == 4, "PES2 data_size=4");
        check(v.size() == 2 && v[0].data && (uint8_t)v[0].data[0] == 0xa1 && (uint8_t)v[0].data[2] == 0xa3,
              "PES1 payload a1a2a3");
        check(v.size() == 2 && v[1].data && (uint8_t)v[1].data[0] == 0xb1 && (uint8_t)v[1].data[3] == 0xb4,
              "PES2 payload b1b2b3b4 (proves pointer offset correct)");
        check(fl == 14, "pes_header_len kept as first PES (14)");
    }

    // 2) 单个无界视频 PES(id=E0, length=0)：解析出 1 个，data_size 为剩余 payload
    {
        int fl = 0;
        QByteArray p = pkt("000001e00000808005" "2100030001" "b1b2b3b4b5");
        printf("\nCase 2 (single unbounded video PES):\n");
        std::vector<PESHeader> v = parsePES(p, &fl);
        check(v.size() == 1, "1 PES parsed");
        check(v.size() == 1 && v[0].stream_id == 0xE0, "stream_id=0xE0");
        check(v.size() == 1 && v[0].PES_packet_length == 0, "PES_packet_length=0 (unbounded)");
        check(v.size() == 1 && v[0].data_size == 5, "data_size=5 (rest of pack)");
    }

    // 3) 有界 PES + 无界视频 PES：有界应精确跳到下一个 000001，共 2 个
    {
        int fl = 0;
        QByteArray p = pkt("000001c0000b808005" "2100030001" "a1a2a3"
                           "000001e00000808005" "2100030001" "b1b2b3");
        printf("\nCase 3 (bounded audio + unbounded video):\n");
        std::vector<PESHeader> v = parsePES(p, &fl);
        check(v.size() == 2, "2 PES parsed");
        check(v.size() == 2 && v[0].stream_id == 0xC0 && v[1].stream_id == 0xE0, "ids C0 then E0");
        check(v.size() == 2 && v[1].data_size == 3, "video data_size=3 (bounded skip was exact)");
    }

    // 4) 无 PES（PSM 后即结束）：应返回 0 且不越界/不抛
    {
        int fl = 0;
        QByteArray p = pkt("");
        printf("\nCase 4 (no PES payload, regression):\n");
        std::vector<PESHeader> v = parsePES(p, &fl);
        check(v.empty(), "0 PES parsed");
        check(fl == 0, "pes_header_len=0");
    }

    printf("\n==== %s (%d failures) ====\n", g_fail == 0 ? "ALL PASS" : "SOME FAILED", g_fail);
    return g_fail == 0 ? 0 : 1;
}
