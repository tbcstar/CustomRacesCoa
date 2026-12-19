// RealID friends protocol layer (RealIdProtocol.h/.cpp): opcode constants, atomic decoders (every byte prefix
// truncated must fail), wire bytes of the six senders, and the code-point / target validation helpers.
#include "CoA/Source/Modules/RealId/RealIdProtocol.h"
#include "CoA/Tests/Support.h"
#include "CoA/Tests/TestMain.h"
#include <cstdint>
#include <string>
#include <vector>

using namespace CoA::RealId;
using CoATest::Bytes;

namespace {
    // Every strict prefix of a valid packet must be rejected; the whole packet must decode.
    template <typename T>
    void AllPrefixesFail(const Bytes& bytes, bool (*decode)(const CDataStore&, T&)) {
        for (size_t n = 0; n < bytes.data.size(); ++n) {
            std::vector<uint8_t> cut(bytes.data.begin(), bytes.data.begin() + n);
            CDataStore msg(cut.data(), static_cast<uint32_t>(cut.size()));
            T out{};
            CHECK(!decode(msg, out));
        }
        CDataStore whole(const_cast<uint8_t*>(bytes.data.data()), static_cast<uint32_t>(bytes.data.size()));
        T out{};
        CHECK(decode(whole, out));
    }

    Bytes OnlineFriend(uint32_t presenceId, const char* name, uint8_t flags, uint8_t team) {
        Bytes b;
        b.U32(presenceId).Name(name).Name("note").U8(1);
        b.U64(0x1122334455667788ULL).Name("Char").U8(5).U8(4).U8(60).U32(1519).U8(flags).U8(team);
        return b;
    }

    Bytes OfflineFriend(uint32_t presenceId, const char* name) {
        Bytes b;
        b.U32(presenceId).Name(name).Name("").U8(0);
        return b;
    }

    CDataStore View(const Bytes& b) {
        return CDataStore(const_cast<uint8_t*>(b.data.data()), static_cast<uint32_t>(b.data.size()));
    }
}

COA_TEST(RealIdOpcodes) {
    CHECK(CMSG_REALID_HELLO == 0x5EA);
    CHECK(CMSG_REALID_INVITE == 0x5EB);
    CHECK(CMSG_REALID_INVITE_RESPOND == 0x5EC);
    CHECK(CMSG_REALID_REMOVE == 0x5ED);
    CHECK(CMSG_REALID_SET_NOTE == 0x5EE);
    CHECK(CMSG_REALID_WHISPER == 0x5EF);
    CHECK(SMSG_REALID_WHISPER == 0x5CF);
    CHECK(SMSG_REALID_RESULT == 0x5D0);
    CHECK(SMSG_REALID_FRIEND_UPDATE == 0x5D6);
    CHECK(SMSG_REALID_FRIEND_REMOVED == 0x5D7);
    CHECK(SMSG_REALID_INVITE_ADDED == 0x5D8);
    CHECK(SMSG_REALID_INVITE_REMOVED == 0x5D9);
    CHECK(SMSG_REALID_FEATURE == 0x5F0);
    CHECK(SMSG_REALID_LIST == 0x5F1);
    const uint16_t ops[] = {
        CMSG_REALID_HELLO, CMSG_REALID_INVITE, CMSG_REALID_INVITE_RESPOND, CMSG_REALID_REMOVE, CMSG_REALID_SET_NOTE,
        CMSG_REALID_WHISPER, SMSG_REALID_WHISPER, SMSG_REALID_RESULT, SMSG_REALID_FRIEND_UPDATE, SMSG_REALID_FRIEND_REMOVED,
        SMSG_REALID_INVITE_ADDED, SMSG_REALID_INVITE_REMOVED, SMSG_REALID_FEATURE, SMSG_REALID_LIST,
    };
    const size_t opCount = sizeof(ops) / sizeof(ops[0]);
    CHECK(opCount == 14);
    for (size_t i = 0; i < opCount; ++i) {
        for (size_t j = i + 1; j < opCount; ++j) {
            CHECK(ops[i] != ops[j]);
        }
    }
    CHECK(kMaxStringBytes == 4096);
    CHECK(kMaxFriends == 128);
    CHECK(kMaxInvites == 64);
}

COA_TEST(RealIdDecodeFeature) {
    Bytes b;
    b.U8(1).U32(0xA1B2C3D4u);
    CDataStore msg = View(b);
    FeaturePacket f;
    CHECK(DecodeFeature(msg, f));
    CHECK(f.enabled == 1);
    CHECK(f.ownAccountId == 0xA1B2C3D4u);
    CHECK(msg.m_read == 0);

    Bytes off;
    off.U8(0).U32(0);
    CDataStore m0 = View(off);
    FeaturePacket f0;
    f0.enabled = 1;
    f0.ownAccountId = 9;
    CHECK(DecodeFeature(m0, f0));
    CHECK(f0.enabled == 0);
    CHECK(f0.ownAccountId == 0);

    Bytes bad;
    bad.U8(2).U32(1);
    CDataStore mb = View(bad);
    FeaturePacket fb;
    fb.enabled = 7;
    fb.ownAccountId = 7;
    CHECK(!DecodeFeature(mb, fb));
    CHECK(fb.enabled == 7);
    CHECK(fb.ownAccountId == 7);

    Bytes trailing;
    trailing.U8(1).U32(5).U8(0xAA).U32(123);
    CDataStore mt = View(trailing);
    FeaturePacket ft;
    CHECK(DecodeFeature(mt, ft));
    CHECK(ft.enabled == 1);
    CHECK(ft.ownAccountId == 5);

    AllPrefixesFail(b, DecodeFeature);
}

COA_TEST(RealIdDecodeWhisper) {
    Bytes b;
    b.U32(77).U8(1).Name("hello");
    CDataStore msg = View(b);
    WhisperPacket w;
    CHECK(DecodeWhisper(msg, w));
    CHECK(w.presenceId == 77);
    CHECK(w.direction == 1);
    CHECK(w.text == "hello");
    CHECK(msg.m_read == 0);

    Bytes incoming;
    incoming.U32(5).U8(0).Name("hi there");
    CDataStore mi = View(incoming);
    WhisperPacket wi;
    CHECK(DecodeWhisper(mi, wi));
    CHECK(wi.direction == 0);
    CHECK(wi.text == "hi there");

    Bytes badDir;
    badDir.U32(5).U8(2).Name("x");
    CDataStore mbd = View(badDir);
    WhisperPacket wbd;
    wbd.presenceId = 9;
    CHECK(!DecodeWhisper(mbd, wbd));
    CHECK(wbd.presenceId == 9);

    Bytes empty;
    empty.U32(5).U8(0).U32(0);
    CDataStore me = View(empty);
    WhisperPacket we;
    CHECK(DecodeWhisper(me, we));
    CHECK(we.text.empty());

    // length prefix past the end of the packet must fail without trusting the length
    Bytes lie;
    lie.U32(1).U8(0).U32(50).Raw("abc", 3);
    CDataStore ml = View(lie);
    WhisperPacket wl;
    CHECK(!DecodeWhisper(ml, wl));

    Bytes trailing;
    trailing.U32(3).U8(0).Name("ok").U32(0xDEADBEEF);
    CDataStore mtr = View(trailing);
    WhisperPacket wtr;
    CHECK(DecodeWhisper(mtr, wtr));
    CHECK(wtr.text == "ok");

    // 4096 bytes is the string cap; one more is rejected
    std::string blob(4096, 'x');
    Bytes ok;
    ok.U32(1).U8(0).U32(4096).Raw(blob.data(), 4096);
    CDataStore mok = View(ok);
    WhisperPacket wok;
    CHECK(DecodeWhisper(mok, wok));
    CHECK(wok.text.size() == 4096);
    std::string big(4097, 'x');
    Bytes over;
    over.U32(1).U8(0).U32(4097).Raw(big.data(), 4097);
    CDataStore mover = View(over);
    WhisperPacket wover;
    CHECK(!DecodeWhisper(mover, wover));

    AllPrefixesFail(b, DecodeWhisper);
}

COA_TEST(RealIdDecodeResult) {
    for (uint8_t code = 0; code <= 7; ++code) {
        Bytes b;
        b.U8(code);
        CDataStore msg = View(b);
        uint8_t out = 0xFF;
        CHECK(DecodeResult(msg, out));
        CHECK(out == code);
        CHECK(msg.m_read == 0);
    }
    const int badCodes[] = {8, 9, 15, 128, 255};
    for (const int code : badCodes) {
        Bytes b;
        b.U8(static_cast<uint8_t>(code));
        CDataStore msg = View(b);
        uint8_t out = 0x55;
        CHECK(!DecodeResult(msg, out));
        CHECK(out == 0x55);
    }
    Bytes none;
    CDataStore m0 = View(none);
    uint8_t out = 0x55;
    CHECK(!DecodeResult(m0, out));
    CHECK(out == 0x55);

    Bytes trailing;
    trailing.U8(3).U8(9);
    CDataStore mt = View(trailing);
    uint8_t t = 0;
    CHECK(DecodeResult(mt, t));
    CHECK(t == 3);
}

COA_TEST(RealIdDecodeFriendUpdate) {
    Bytes b = OnlineFriend(7, "Alice", 3, 1);
    CDataStore msg = View(b);
    FriendRecord rec;
    CHECK(DecodeFriendUpdate(msg, rec));
    CHECK(msg.m_read == 0);
    CHECK(rec.presenceId == 7);
    CHECK(rec.displayName == "Alice");
    CHECK(rec.note == "note");
    CHECK(rec.online);
    CHECK(rec.guid == 0x1122334455667788ULL);
    CHECK(rec.charName == "Char");
    CHECK(rec.classId == 5);
    CHECK(rec.raceId == 4);
    CHECK(rec.level == 60);
    CHECK(rec.zoneId == 1519);
    CHECK(rec.flags == 3);
    CHECK(rec.Afk());
    CHECK(rec.Dnd());
    CHECK(rec.team == 1);

    Bytes calm = OnlineFriend(8, "Bob", 0, 2);
    CDataStore mc = View(calm);
    FriendRecord rc;
    CHECK(DecodeFriendUpdate(mc, rc));
    CHECK(!rc.Afk());
    CHECK(!rc.Dnd());
    CHECK(rc.team == 2);

    Bytes afk = OnlineFriend(8, "Bob", 1, 0);
    CDataStore ma = View(afk);
    FriendRecord ra;
    CHECK(DecodeFriendUpdate(ma, ra));
    CHECK(ra.Afk());
    CHECK(!ra.Dnd());

    // offline record: the online-only fields are absent from the byte stream
    Bytes off = OfflineFriend(12, "Bob");
    CDataStore mo = View(off);
    FriendRecord ro;
    ro.presenceId = 99;
    ro.online = true;
    CHECK(DecodeFriendUpdate(mo, ro));
    CHECK(ro.presenceId == 12);
    CHECK(ro.displayName == "Bob");
    CHECK(ro.note.empty());
    CHECK(!ro.online);
    CHECK(ro.guid == 0);
    CHECK(ro.charName.empty());
    CHECK(ro.classId == 0);
    CHECK(ro.raceId == 0);
    CHECK(ro.level == 0);
    CHECK(ro.zoneId == 0);
    CHECK(ro.flags == 0);
    CHECK(ro.team == 0);
    CHECK(!ro.Afk());
    CHECK(!ro.Dnd());

    // bytes that look like online fields after online=0 stay trailing data and are ignored
    Bytes offGarbage = off;
    offGarbage.U64(0xFFFFFFFFFFULL).Name("Ghost").U8(1).U8(1).U8(80).U32(1).U8(3).U8(1);
    CDataStore mog = View(offGarbage);
    FriendRecord rog;
    CHECK(DecodeFriendUpdate(mog, rog));
    CHECK(!rog.online);
    CHECK(rog.guid == 0);
    CHECK(rog.charName.empty());
    CHECK(rog.team == 0);

    // enum checks
    Bytes badOnline;
    badOnline.U32(5).Name("x").Name("").U8(2);
    CDataStore mbo = View(badOnline);
    FriendRecord rbo;
    rbo.presenceId = 0xAA;
    CHECK(!DecodeFriendUpdate(mbo, rbo));
    CHECK(rbo.presenceId == 0xAA);

    Bytes badTeam = OnlineFriend(5, "x", 0, 3);
    CDataStore mbt = View(badTeam);
    FriendRecord rbt;
    CHECK(!DecodeFriendUpdate(mbt, rbt));

    // a leading 0xFF flags byte is fine (only bits 0/1 are interpreted)
    Bytes wild = OnlineFriend(5, "x", 0xFF, 0);
    CDataStore mw = View(wild);
    FriendRecord rw;
    CHECK(DecodeFriendUpdate(mw, rw));
    CHECK(rw.Afk());
    CHECK(rw.Dnd());
    CHECK(rw.flags == 0xFF);

    // string length over the 4096 cap
    std::string big(4097, 'a');
    Bytes over;
    over.U32(1).U32(4097).Raw(big.data(), 4097);
    CDataStore mover = View(over);
    FriendRecord rover;
    CHECK(!DecodeFriendUpdate(mover, rover));

    // trailing bytes after an online record are ignored
    Bytes trailing = b;
    trailing.U8(0xEE).U32(7);
    CDataStore mtr = View(trailing);
    FriendRecord rtr;
    CHECK(DecodeFriendUpdate(mtr, rtr));
    CHECK(rtr.presenceId == 7);

    AllPrefixesFail(b, DecodeFriendUpdate);
    AllPrefixesFail(off, DecodeFriendUpdate);
}

COA_TEST(RealIdDecodeRemovedPackets) {
    Bytes f;
    f.U32(0xDEADBEEFu);
    CDataStore mf = View(f);
    uint32_t presence = 0;
    CHECK(DecodeFriendRemoved(mf, presence));
    CHECK(presence == 0xDEADBEEFu);
    CHECK(mf.m_read == 0);
    Bytes ft = f;
    ft.U32(123);
    CDataStore mft = View(ft);
    uint32_t pt = 0;
    CHECK(DecodeFriendRemoved(mft, pt));
    CHECK(pt == 0xDEADBEEFu);
    AllPrefixesFail(f, DecodeFriendRemoved);

    Bytes i;
    i.U32(4242);
    CDataStore mi = View(i);
    uint32_t invite = 0;
    CHECK(DecodeInviteRemoved(mi, invite));
    CHECK(invite == 4242);
    CHECK(mi.m_read == 0);
    uint32_t keep = 0xBB;
    Bytes zero;
    CDataStore m0 = View(zero);
    CHECK(!DecodeInviteRemoved(m0, keep));
    CHECK(keep == 0xBB);
    AllPrefixesFail(i, DecodeInviteRemoved);
}

COA_TEST(RealIdDecodeInviteAdded) {
    Bytes b;
    b.U32(91).Name("alice@example.com").Name("note").U32(1234567890u);
    CDataStore msg = View(b);
    Invite inv;
    CHECK(DecodeInviteAdded(msg, inv));
    CHECK(msg.m_read == 0);
    CHECK(inv.inviteId == 91);
    CHECK(inv.displayName == "alice@example.com");
    CHECK(inv.note == "note");
    CHECK(inv.sentTime == 1234567890u);

    Bytes empty;
    empty.U32(0).U32(0).U32(0).U32(0);
    CDataStore me = View(empty);
    Invite ie;
    CHECK(DecodeInviteAdded(me, ie));
    CHECK(ie.inviteId == 0);
    CHECK(ie.displayName.empty());
    CHECK(ie.note.empty());
    CHECK(ie.sentTime == 0);

    Bytes trailing = b;
    trailing.U8(0x77);
    CDataStore mt = View(trailing);
    Invite it;
    CHECK(DecodeInviteAdded(mt, it));
    CHECK(it.inviteId == 91);

    Bytes truncated;
    truncated.U32(5);
    CDataStore mtr = View(truncated);
    Invite keep;
    keep.inviteId = 0xAA;
    keep.displayName = "keep";
    CHECK(!DecodeInviteAdded(mtr, keep));
    CHECK(keep.inviteId == 0xAA);
    CHECK(keep.displayName == "keep");

    AllPrefixesFail(b, DecodeInviteAdded);
}

COA_TEST(RealIdDecodeList) {
    Bytes b;
    b.U32(2);
    b.U32(11).Name("Alice").Name("best").U8(1).U64(0x0102030405060708ULL).Name("Alicia").U8(5).U8(4).U8(60).U32(1519).U8(2).U8(1);
    b.U32(12).Name("Bob").Name("").U8(0);
    b.U32(1);
    b.U32(77).Name("Carol").Name("inv").U32(555);
    CDataStore msg = View(b);
    ListPacket list;
    CHECK(DecodeList(msg, list));
    CHECK(msg.m_read == 0);
    CHECK(list.friends.size() == 2);
    CHECK(list.invites.size() == 1);
    CHECK(list.friends[0].presenceId == 11);
    CHECK(list.friends[0].displayName == "Alice");
    CHECK(list.friends[0].note == "best");
    CHECK(list.friends[0].online);
    CHECK(list.friends[0].guid == 0x0102030405060708ULL);
    CHECK(list.friends[0].charName == "Alicia");
    CHECK(list.friends[0].classId == 5 && list.friends[0].raceId == 4 && list.friends[0].level == 60);
    CHECK(list.friends[0].zoneId == 1519);
    CHECK(!list.friends[0].Afk());
    CHECK(list.friends[0].Dnd());
    CHECK(list.friends[0].team == 1);
    CHECK(list.friends[1].presenceId == 12);
    CHECK(list.friends[1].displayName == "Bob");
    CHECK(!list.friends[1].online);
    CHECK(list.friends[1].guid == 0);
    CHECK(list.friends[1].charName.empty());
    CHECK(list.invites[0].inviteId == 77);
    CHECK(list.invites[0].displayName == "Carol");
    CHECK(list.invites[0].note == "inv");
    CHECK(list.invites[0].sentTime == 555);

    Bytes trailing = b;
    trailing.U8(0xAA).U32(0);
    CDataStore mt = View(trailing);
    ListPacket lt;
    CHECK(DecodeList(mt, lt));
    CHECK(lt.friends.size() == 2);
    CHECK(lt.invites.size() == 1);

    AllPrefixesFail(b, DecodeList);
}

COA_TEST(RealIdDecodeListBoundsAndDuplicates) {
    Bytes empty;
    empty.U32(0).U32(0);
    CDataStore me = View(empty);
    ListPacket le;
    le.friends.resize(3);
    CHECK(DecodeList(me, le));
    CHECK(le.friends.empty());
    CHECK(le.invites.empty());

    Bytes overFriends;
    overFriends.U32(129).U32(0);
    CDataStore mof = View(overFriends);
    ListPacket lof;
    CHECK(!DecodeList(mof, lof));

    Bytes huge;
    huge.U32(0xFFFFFFFFu);
    CDataStore mh = View(huge);
    ListPacket lh;
    CHECK(!DecodeList(mh, lh));

    // count passes the cap check but the payload cannot hold n minimal records
    Bytes shortN;
    shortN.U32(128);
    CDataStore msn = View(shortN);
    ListPacket lsn;
    CHECK(!DecodeList(msn, lsn));

    Bytes overInvites;
    overInvites.U32(0).U32(65);
    CDataStore moi = View(overInvites);
    ListPacket loi;
    CHECK(!DecodeList(moi, loi));

    Bytes shortM;
    shortM.U32(0).U32(64);
    CDataStore msm = View(shortM);
    ListPacket lsm;
    CHECK(!DecodeList(msm, lsm));

    // duplicate ids keep the first occurrence
    Bytes dup;
    dup.U32(2);
    dup.U32(5).Name("first").Name("").U8(0);
    dup.U32(5).Name("second").Name("x").U8(0);
    dup.U32(2);
    dup.U32(9).Name("i1").Name("").U32(1);
    dup.U32(9).Name("i2").Name("").U32(2);
    CDataStore md = View(dup);
    ListPacket ld;
    CHECK(DecodeList(md, ld));
    CHECK(ld.friends.size() == 1);
    CHECK(ld.friends[0].displayName == "first");
    CHECK(ld.invites.size() == 1);
    CHECK(ld.invites[0].displayName == "i1");
    CHECK(ld.invites[0].sentTime == 1);

    // failure halfway discards the whole list and leaves the caller's object untouched
    Bytes partial;
    partial.U32(2);
    partial.U32(5).Name("first").Name("").U8(0);
    partial.U32(6).Name("broken");
    CDataStore mp = View(partial);
    ListPacket pre;
    pre.friends.resize(1);
    pre.friends[0].presenceId = 0xAAAA;
    pre.invites.resize(1);
    pre.invites[0].inviteId = 3;
    CHECK(!DecodeList(mp, pre));
    CHECK(pre.friends.size() == 1);
    CHECK(pre.friends[0].presenceId == 0xAAAA);
    CHECK(pre.invites.size() == 1);
    CHECK(pre.invites[0].inviteId == 3);

    // invalid enum inside a record poisons the whole list
    Bytes badOnline;
    badOnline.U32(1);
    badOnline.U32(5).Name("x").Name("").U8(2);
    CDataStore mbo = View(badOnline);
    ListPacket lbo;
    CHECK(!DecodeList(mbo, lbo));

    Bytes badTeam;
    badTeam.U32(1);
    badTeam.U32(5).Name("x").Name("").U8(1).U64(1).Name("c").U8(1).U8(1).U8(1).U32(1).U8(0).U8(3);
    CDataStore mbt = View(badTeam);
    ListPacket lbt;
    CHECK(!DecodeList(mbt, lbt));

    // a string past 4096 inside a record rejects the list
    std::string big(4097, 'a');
    Bytes overStr;
    overStr.U32(1);
    overStr.U32(1).U32(4097).Raw(big.data(), 4097);
    CDataStore mos = View(overStr);
    ListPacket los;
    CHECK(!DecodeList(mos, los));
}

COA_TEST(RealIdSendPackets) {
    CoATest::RecordPackets();

    SendHello();
    CHECK(CoATest::SentPackets().size() == 1);
    CHECK(CoATest::SentPackets()[0] == CoATest::Expected(CMSG_REALID_HELLO, Bytes()));
    CHECK(CoATest::SentPackets()[0].size() == 4);

    const std::string target = "alice@example.com";
    const std::string note = "\xE5\xA4\x87\xE6\xB3\xA8\xF0\x9F\x98\x80";
    SendInvite(target, note);
    CHECK(CoATest::SentPackets().size() == 2);
    Bytes invite;
    invite.U32(17).Raw(target.data(), 17).U32(10).Raw(note.data(), 10);
    CHECK(CoATest::SentPackets()[1] == CoATest::Expected(CMSG_REALID_INVITE, invite));
    const std::vector<uint8_t>& raw = CoATest::SentPackets()[1];
    CHECK(raw.size() == 4 + 4 + target.size() + 4 + note.size());
    CHECK(raw[0] == 0xEB && raw[1] == 0x05 && raw[2] == 0 && raw[3] == 0);
    CHECK(raw[4] == 17 && raw[5] == 0 && raw[6] == 0 && raw[7] == 0);
    CHECK(raw[25] == 10 && raw[26] == 0 && raw[27] == 0 && raw[28] == 0);

    SendInvite("", "");
    CHECK(CoATest::SentPackets().size() == 3);
    CHECK(CoATest::SentPackets()[2] == CoATest::Expected(CMSG_REALID_INVITE, Bytes().U32(0).U32(0)));
    CHECK(CoATest::SentPackets()[2].size() == 4 + 8);

    SendInviteRespond(0x01020304u, true);
    CHECK(CoATest::SentPackets().size() == 4);
    CHECK(CoATest::SentPackets()[3] == CoATest::Expected(CMSG_REALID_INVITE_RESPOND, Bytes().U32(0x01020304u).U8(1)));
    SendInviteRespond(7, false);
    CHECK(CoATest::SentPackets().size() == 5);
    CHECK(CoATest::SentPackets()[4] == CoATest::Expected(CMSG_REALID_INVITE_RESPOND, Bytes().U32(7).U8(0)));

    SendRemove(0xCAFEBABEu);
    CHECK(CoATest::SentPackets().size() == 6);
    CHECK(CoATest::SentPackets()[5] == CoATest::Expected(CMSG_REALID_REMOVE, Bytes().U32(0xCAFEBABEu)));

    SendSetNote(42, "n");
    CHECK(CoATest::SentPackets().size() == 7);
    CHECK(CoATest::SentPackets()[6] == CoATest::Expected(CMSG_REALID_SET_NOTE, Bytes().U32(42).U32(1).Raw("n", 1)));
    SendSetNote(42, "");
    CHECK(CoATest::SentPackets().size() == 8);
    CHECK(CoATest::SentPackets()[7] == CoATest::Expected(CMSG_REALID_SET_NOTE, Bytes().U32(42).U32(0)));

    SendWhisper(9, "hi");
    CHECK(CoATest::SentPackets().size() == 9);
    CHECK(CoATest::SentPackets()[8] == CoATest::Expected(CMSG_REALID_WHISPER, Bytes().U32(9).U32(2).Raw("hi", 2)));
    SendWhisper(9, "");
    CHECK(CoATest::SentPackets().size() == 10);
    CHECK(CoATest::SentPackets()[9] == CoATest::Expected(CMSG_REALID_WHISPER, Bytes().U32(9).U32(0)));

    CoATest::StopRecordingPackets();
}

COA_TEST(RealIdCodePointCounting) {
    CHECK(CountCodePoints("") == 0);
    CHECK(CountCodePoints("abc") == 3);
    CHECK(CountCodePoints("h\xC3\xA9llo") == 5);
    CHECK(CountCodePoints("\xE6\xB1\x89\xE5\xAD\x97") == 2);
    CHECK(CountCodePoints("\xF0\x9F\x98\x80") == 1);
    CHECK(CountCodePoints("a\xE6\xB1\x89\xF0\x9F\x98\x80") == 3);
    // invalid or truncated sequences count one code point per byte
    CHECK(CountCodePoints("\xFF") == 1);
    CHECK(CountCodePoints("\x80") == 1);
    CHECK(CountCodePoints("\xC3") == 1);
    CHECK(CountCodePoints("\xE4\xB8") == 2);
    CHECK(CountCodePoints("\xF0\x9F\x98") == 3);
    CHECK(CountCodePoints("\xC0\x80") == 2);
    CHECK(CountCodePoints("\xED\xA0\x80") == 3);
    CHECK(CountCodePoints("\xF4\x90\x80\x80") == 4);
    CHECK(CountCodePoints("a\xFF" "b") == 3);
}

COA_TEST(RealIdTruncateCodePoints) {
    const std::string mixed = "a\xC3\xA9\xE6\xB1\x89\xF0\x9F\x98\x80" "b";
    CHECK(CountCodePoints(mixed) == 5);
    CHECK(TruncateCodePoints(mixed, 0).empty());
    CHECK(TruncateCodePoints(mixed, 1) == "a");
    CHECK(TruncateCodePoints(mixed, 2) == "a\xC3\xA9");
    CHECK(TruncateCodePoints(mixed, 3) == "a\xC3\xA9\xE6\xB1\x89");
    CHECK(TruncateCodePoints(mixed, 4) == "a\xC3\xA9\xE6\xB1\x89\xF0\x9F\x98\x80");
    CHECK(TruncateCodePoints(mixed, 5) == mixed);
    CHECK(TruncateCodePoints(mixed, 99) == mixed);

    for (size_t n = 0; n <= 5; ++n) {
        const std::string cut = TruncateCodePoints(mixed, n);
        CHECK(cut.size() <= mixed.size());
        CHECK(mixed.compare(0, cut.size(), cut) == 0);
        CHECK(CountCodePoints(cut) == n);
    }

    std::string han;
    for (int i = 0; i < 300; ++i) {
        han += "\xE6\xB1\x89";
    }
    const std::string cutHan = TruncateCodePoints(han, 127);
    CHECK(CountCodePoints(cutHan) == 127);
    CHECK(cutHan.size() == 127 * 3);

    std::string emoji;
    for (int i = 0; i < 300; ++i) {
        emoji += "\xF0\x9F\x98\x80";
    }
    const std::string cutEmoji = TruncateCodePoints(emoji, 255);
    CHECK(CountCodePoints(cutEmoji) == 255);
    CHECK(cutEmoji.size() == 255 * 4);

    CHECK(TruncateCodePoints("\xE4\xB8\xAD", 1) == "\xE4\xB8\xAD");
    CHECK(TruncateCodePoints("\xFF\xFE", 1) == std::string("\xFF", 1));
    CHECK(TruncateCodePoints("\xE4\xB8", 1) == std::string("\xE4", 1));
}

COA_TEST(RealIdIsValidTarget) {
    CHECK(!IsValidTarget(""));
    CHECK(IsValidTarget("a@b"));
    CHECK(IsValidTarget("user@example.com"));
    CHECK(IsValidTarget("@"));
    CHECK(IsValidTarget("a b@c d"));
    CHECK(IsValidTarget("1"));
    CHECK(IsValidTarget("4294967295"));
    CHECK(!IsValidTarget("4294967296"));
    CHECK(!IsValidTarget("12345678901"));
    CHECK(!IsValidTarget("0"));
    CHECK(IsValidTarget("1234567890"));
    CHECK(!IsValidTarget("9999999999"));
    CHECK(IsValidTarget("0000000001"));
    CHECK(!IsValidTarget("0000000000"));
    CHECK(IsValidTarget("2147483648"));
    CHECK(!IsValidTarget(" 12"));
    CHECK(!IsValidTarget("12 "));
    CHECK(!IsValidTarget("12a"));
    CHECK(!IsValidTarget("a12"));
    CHECK(!IsValidTarget("-1"));
    CHECK(!IsValidTarget("+1"));
    CHECK(!IsValidTarget("\xEF\xBC\x91\xEF\xBC\x92\xEF\xBC\x93"));
    CHECK(!IsValidTarget("1 2"));
    CHECK(IsValidTarget(" 1@x"));
}
