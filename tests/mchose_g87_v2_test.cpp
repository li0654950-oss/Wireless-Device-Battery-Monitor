// Receiver layout from the G87 V2 (1K) dump. Replies are synthetic BY frames.
#include "../src/drivers/drivers.h"
#include <cstdio>

static std::vector<BYTE> commands;
static BYTE level = 72;
static bool charging = false;

bool HidDev::Open(const HidColl& c) { c_ = c; return true; }
void HidDev::Close() {}
void HidDev::Flush() {}
std::wstring HidProduct(const HidColl&) { return L"MCHOSE 2.4G Wireless"; }
std::wstring Hex4(USHORT v) {
    wchar_t text[5];
    swprintf(text, 5, L"%04X", v);
    return text;
}
bool HidDev::Write(const std::vector<BYTE>& data, int) {
    if (data.size() != 20 || data[0] != 0x13) return false;
    commands.push_back(data[1]);
    return true;
}
int HidDev::Read(std::vector<BYTE>& r, int) {
    r = {0x13, commands.back(), 1, 0};
    r.resize(20);
    if (r[1] == 0x05) {
        r[5] = 0x0A;
        r[10] = 0x34;
    } else if (r[1] == 0x4A) {
        r[5] = level;
        r[6] = charging ? 0x10 : 0;
    } else return -1;
    return 20;
}

int main() {
    HidColl c;
    c.vid = 0x3837;
    c.pid = 0x201B;
    c.iface = 1;
    c.caps.UsagePage = 0xFF02;
    c.caps.Usage = 2;
    c.caps.InputReportByteLength = c.caps.OutputReportByteLength = 20;
    PollContext ctx;
    auto other = c;
    other.iface = 0;
    ctx.colls.push_back(other);
    other = c;
    other.caps.UsagePage = 0xFF04;
    ctx.colls.push_back(other);
    other = c;
    other.caps.InputReportByteLength = 65;
    ctx.colls.push_back(other);
    PollAula(ctx);
    if (!commands.empty() || !ctx.out.empty()) return 1;

    ctx.colls.push_back(c);
    PollAula(ctx);
    if (commands != std::vector<BYTE>{0x05, 0x4A} || ctx.out.size() != 1 || !ctx.IsClaimed(c.vid, c.pid)) return 2;
    const auto& s = ctx.out.front();
    if (s.name != L"MCHOSE G87 V2" || s.kind != DeviceKind::Keyboard || s.percent != 72 || s.charging) return 3;

    charging = true;
    PollContext wired;
    wired.colls.push_back(c);
    PollAula(wired);
    if (wired.out.size() != 1 || !wired.out.front().charging || wired.out.front().percent != -1) return 4;

    level = 101;
    PollContext invalid;
    invalid.colls.push_back(c);
    PollAula(invalid);
    if (!invalid.out.empty() || invalid.IsClaimed(c.vid, c.pid)) return 5;
    return 0;
}
