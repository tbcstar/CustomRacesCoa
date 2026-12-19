// RealID state store (RealIdState.h/.cpp): RESULT attribution (AC-24), wait timers, FEATURE(0) wipe, list/invite
// upsert invariants and HELLO retry, all on local Store instances with injected timestamps.
#include "CoA/Source/Modules/RealId/RealIdState.h"
#include "CoA/Tests/TestMain.h"
#include <string>
#include <vector>

using namespace CoA::RealId;

namespace {
    FriendRecord MakeFriend(uint32_t presenceId, const char* name, const char* note = "") {
        FriendRecord rec;
        rec.presenceId = presenceId;
        rec.displayName = name;
        rec.note = note;
        rec.online = true;
        rec.guid = 0x1000 + presenceId;
        rec.charName = "Char";
        rec.classId = 1;
        rec.raceId = 2;
        rec.level = 60;
        rec.zoneId = 1519;
        rec.flags = 3;
        rec.team = 1;
        return rec;
    }

    Invite MakeInvite(uint32_t inviteId, const char* name) {
        Invite inv;
        inv.inviteId = inviteId;
        inv.displayName = name;
        inv.note = "note";
        inv.sentTime = 1234;
        return inv;
    }

    Store ReadyStore() {
        Store s;
        s.StartSession(1000);
        s.SetFeature(true, 42);
        return s;
    }
}

COA_TEST(RealIdStateLifecycleAndFeatureGate) {
    Store s;
    CHECK(!s.SessionActive());
    CHECK(!s.FeatureKnown());
    CHECK(!s.Enabled());
    CHECK(!s.ListLoaded());
    CHECK(s.OwnAccountId() == 0);
    CHECK(s.Friends().empty());
    CHECK(s.Invites().empty());
    CHECK(s.Waits().empty());
    CHECK(s.LastResult().seq == 0);
    CHECK(s.LastResult().kind == 0);
    CHECK(s.LastResult().code == 0);
    CHECK(s.LastResult().targetId == 0);
    CHECK(s.LastResult().text.empty());
    CHECK(!s.CanSend());
    CHECK(!s.HelloRetryDue(1000000));
    CHECK(s.FindFriend(1) == nullptr);

    s.StartSession(1000);
    CHECK(s.SessionActive());
    CHECK(!s.FeatureKnown());
    CHECK(!s.Enabled());
    CHECK(!s.CanSend());
    s.SetFeature(true, 77);
    CHECK(s.FeatureKnown());
    CHECK(s.Enabled());
    CHECK(s.OwnAccountId() == 77);
    CHECK(s.CanSend());

    s.SetList({MakeFriend(1, "Ann"), MakeFriend(2, "Bob")}, {MakeInvite(1, "Cid")});
    CHECK(s.ListLoaded());
    CHECK(s.Friends().size() == 2);
    s.AddWait(kWaitInvite, 0, "", 1100);
    CHECK(s.Waits().size() == 1);
    CHECK(s.AttributeResult(0));
    CHECK(s.LastResult().seq == 1);

    // FEATURE(0) clears caches, keeps the session, and disables sending.
    s.SetFeature(false, 77);
    CHECK(s.FeatureKnown());
    CHECK(!s.Enabled());
    CHECK(s.OwnAccountId() == 0);
    CHECK(!s.CanSend());
    CHECK(!s.ListLoaded());
    CHECK(s.Friends().empty());
    CHECK(s.Invites().empty());
    CHECK(s.Waits().empty());
    CHECK(s.LastResult().seq == 0);
    CHECK(s.LastResult().kind == 0);
    CHECK(s.LastResult().code == 0);
    CHECK(s.LastResult().targetId == 0);
    CHECK(s.LastResult().text.empty());

    // Within one session the wait seq keeps increasing; result seq continues after the wipe.
    s.SetFeature(true, 78);
    CHECK(s.Enabled());
    CHECK(s.OwnAccountId() == 78);
    CHECK(s.CanSend());
    s.AddWait(kWaitInvite, 0, "", 1200);
    CHECK(s.Waits().size() == 1);
    CHECK(s.Waits()[0].seq == 2);
    CHECK(s.RecordLocalResult(kWaitInvite, 1));
    CHECK(s.LastResult().seq == 2);
    CHECK(s.LastResult().kind == kWaitInvite);
    CHECK(s.LastResult().code == 1);
    CHECK(s.LastResult().targetId == 0);

    // Reset wipes everything, including feature knowledge, counters and the HELLO retry flag.
    s.Reset();
    CHECK(!s.SessionActive());
    CHECK(!s.FeatureKnown());
    CHECK(!s.Enabled());
    CHECK(!s.CanSend());
    CHECK(s.OwnAccountId() == 0);
    CHECK(s.Friends().empty());
    CHECK(s.Invites().empty());
    CHECK(s.Waits().empty());
    CHECK(s.LastResult().seq == 0);
    s.StartSession(5000);
    s.SetFeature(true, 5);
    s.AddWait(kWaitInvite, 0, "", 5100);
    CHECK(s.Waits()[0].seq == 1);
    CHECK(s.RecordLocalResult(kWaitInvite, 1));
    CHECK(s.LastResult().seq == 1);
}

COA_TEST(RealIdStateHelloRetry) {
    Store s;
    s.StartSession(1000);
    CHECK(s.SessionActive());
    CHECK(!s.FeatureKnown());
    CHECK(!s.HelloRetryDue(1000));
    CHECK(!s.HelloRetryDue(6999));
    CHECK(s.HelloRetryDue(7000));
    s.MarkHelloRetry();
    CHECK(!s.HelloRetryDue(7000));
    CHECK(!s.HelloRetryDue(999999));

    // No session / after Reset: never retry.
    s.Reset();
    CHECK(!s.HelloRetryDue(1000000));

    // A new session resets the retry flag: exactly at 6s the retry is due once.
    s.StartSession(0);
    CHECK(!s.HelloRetryDue(5999));
    CHECK(s.HelloRetryDue(6000));
    s.MarkHelloRetry();
    CHECK(!s.HelloRetryDue(12000));

    // Once FEATURE arrives (even enabled=0) there is no retry.
    s.StartSession(0);
    s.SetFeature(false, 0);
    CHECK(!s.HelloRetryDue(6000));
    CHECK(!s.HelloRetryDue(60000));
    s.StartSession(0);
    s.SetFeature(true, 1);
    CHECK(!s.HelloRetryDue(60000));

    // GetTickCount 32-bit wrap: start 0xFFFFFF00; 6000ms later is 5744 (mod 2^32).
    s.StartSession(0xFFFFFF00ULL);
    CHECK(!s.HelloRetryDue(5743ULL));
    CHECK(s.HelloRetryDue(5744ULL));
}

COA_TEST(RealIdStateListUpsertAndErase) {
    Store s;
    s.StartSession(0);
    s.SetFeature(true, 9);
    s.SetList({MakeFriend(10, "Ann"), MakeFriend(20, "Bob", "buddy"), MakeFriend(30, "Cid")},
              {MakeInvite(1, "Ivy"), MakeInvite(2, "Jay")});
    CHECK(s.ListLoaded());
    CHECK(s.Friends().size() == 3);
    CHECK(s.Invites().size() == 2);
    CHECK(s.Friends()[0].presenceId == 10);
    CHECK(s.Friends()[1].presenceId == 20);
    CHECK(s.Friends()[2].presenceId == 30);
    CHECK(s.Friends()[1].note == "buddy");
    CHECK(s.Invites()[0].inviteId == 1);
    CHECK(s.Invites()[1].inviteId == 2);

    // Online -> offline: in-place replace, online-only fields cleared, order unchanged.
    FriendRecord stale = MakeFriend(20, "Bob", "buddy2");
    stale.online = false;
    stale.guid = 0xDEAD;
    stale.charName = "Stale";
    stale.classId = 7;
    stale.raceId = 8;
    stale.level = 70;
    stale.zoneId = 99;
    stale.flags = 3;
    stale.team = 2;
    s.UpsertFriend(stale);
    CHECK(s.Friends().size() == 3);
    CHECK(s.Friends()[1].presenceId == 20);
    CHECK(s.Friends()[1].displayName == "Bob");
    CHECK(s.Friends()[1].note == "buddy2");
    CHECK(!s.Friends()[1].online);
    CHECK(s.Friends()[1].guid == 0);
    CHECK(s.Friends()[1].charName.empty());
    CHECK(s.Friends()[1].classId == 0);
    CHECK(s.Friends()[1].raceId == 0);
    CHECK(s.Friends()[1].level == 0);
    CHECK(s.Friends()[1].zoneId == 0);
    CHECK(s.Friends()[1].flags == 0);
    CHECK(s.Friends()[1].team == 0);
    CHECK(!s.Friends()[1].Afk());
    CHECK(!s.Friends()[1].Dnd());
    CHECK(s.Friends()[0].presenceId == 10);
    CHECK(s.Friends()[2].presenceId == 30);

    // Offline -> online: in-place replace, fields come back.
    s.UpsertFriend(MakeFriend(20, "Bob", "buddy3"));
    CHECK(s.Friends().size() == 3);
    CHECK(s.Friends()[1].presenceId == 20);
    CHECK(s.Friends()[1].online);
    CHECK(s.Friends()[1].charName == "Char");
    CHECK(s.Friends()[1].note == "buddy3");
    CHECK(s.Friends()[1].Afk());
    CHECK(s.Friends()[1].Dnd());

    // A new presenceId is appended.
    s.UpsertFriend(MakeFriend(40, "Dee"));
    CHECK(s.Friends().size() == 4);
    CHECK(s.Friends()[3].presenceId == 40);

    // Invites dedupe by inviteId (in place); new inviteId appends.
    Invite updated = MakeInvite(2, "Jay2");
    updated.note = "new note";
    updated.sentTime = 9999;
    s.UpsertInvite(updated);
    CHECK(s.Invites().size() == 2);
    CHECK(s.Invites()[1].inviteId == 2);
    CHECK(s.Invites()[1].displayName == "Jay2");
    CHECK(s.Invites()[1].note == "new note");
    CHECK(s.Invites()[1].sentTime == 9999);
    s.UpsertInvite(MakeInvite(3, "Kai"));
    CHECK(s.Invites().size() == 3);
    CHECK(s.Invites()[2].inviteId == 3);

    CHECK(s.FindFriend(20) != nullptr);
    CHECK(s.FindFriend(20)->displayName == "Bob");
    CHECK(s.FindFriend(999) == nullptr);
    const Store& cs = s;
    CHECK(cs.FindFriend(30) != nullptr);
    CHECK(cs.FindFriend(999) == nullptr);

    s.EraseFriend(10);
    CHECK(s.Friends().size() == 3);
    CHECK(s.Friends()[0].presenceId == 20);
    CHECK(s.FindFriend(10) == nullptr);
    s.EraseFriend(10);
    CHECK(s.Friends().size() == 3);

    s.EraseInvite(2);
    CHECK(s.Invites().size() == 2);
    CHECK(s.Invites()[0].inviteId == 1);
    CHECK(s.Invites()[1].inviteId == 3);
    s.EraseInvite(2);
    CHECK(s.Invites().size() == 2);

    // LIST replaces everything (offline normalization + duplicate id merge).
    FriendRecord dupOffline = MakeFriend(50, "Eve");
    dupOffline.online = false;
    dupOffline.charName = "stale";
    s.SetList({MakeFriend(50, "Eve"), dupOffline, MakeFriend(60, "Fay")}, {MakeInvite(7, "Lou")});
    CHECK(s.ListLoaded());
    CHECK(s.Friends().size() == 2);
    CHECK(s.Friends()[0].presenceId == 50);
    CHECK(!s.Friends()[0].online);
    CHECK(s.Friends()[0].charName.empty());
    CHECK(s.Friends()[1].presenceId == 60);
    CHECK(s.Invites().size() == 1);
    CHECK(s.Invites()[0].inviteId == 7);

    s.SetList({}, {});
    CHECK(s.ListLoaded());
    CHECK(s.Friends().empty());
    CHECK(s.Invites().empty());
}

COA_TEST(RealIdStateAc24WhisperEchoThenInvite) {
    // AC-24(1): the dir=1 echo of a successful whisper settles its own wait; INVITE_SENT then lands on Invite.
    Store s = ReadyStore();
    s.AddWait(kWaitWhisper, 21, "hi", 2000);
    CHECK(s.Waits().size() == 1);
    s.OnWhisper(21, 0, "hi");
    CHECK(s.Waits().size() == 1);
    s.OnWhisper(21, 1, "hi");
    CHECK(s.Waits().empty());
    s.AddWait(kWaitInvite, 0, "", 2100);
    CHECK(s.Waits().size() == 1);
    CHECK(s.AttributeResult(0));
    CHECK(s.Waits().empty());
    const ResultNotice& r = s.LastResult();
    CHECK(r.seq == 1);
    CHECK(r.kind == kWaitInvite);
    CHECK(r.code == 0);
    CHECK(r.targetId == 0);
    CHECK(r.text.empty());
}

COA_TEST(RealIdStateAc24SecondWhisperRejected) {
    // AC-24(2): the first whisper echoes; the rejection lands on the second one (target and text).
    Store s = ReadyStore();
    s.AddWait(kWaitWhisper, 21, "first", 2000);
    s.AddWait(kWaitWhisper, 22, "second", 2001);
    s.OnWhisper(21, 1, "first");
    CHECK(s.Waits().size() == 1);
    CHECK(s.Waits()[0].targetId == 22);
    s.OnWhisper(21, 1, "second");
    s.OnWhisper(22, 1, "second ");
    CHECK(s.Waits().size() == 1);
    CHECK(s.AttributeResult(4));
    CHECK(s.Waits().empty());
    const ResultNotice& r = s.LastResult();
    CHECK(r.seq == 1);
    CHECK(r.kind == kWaitWhisper);
    CHECK(r.code == 4);
    CHECK(r.targetId == 22);
    CHECK(r.text == "second");
    CHECK(!s.AttributeResult(4));
    CHECK(s.LastResult().seq == 1);
}

COA_TEST(RealIdStateAc24Interleaved) {
    // AC-24(3): interleaved invite and whisper wait tickets; the earliest legal seq wins.
    Store s = ReadyStore();
    s.AddWait(kWaitInvite, 0, "", 3000);
    s.AddWait(kWaitWhisper, 21, "w", 3001);
    CHECK(s.AttributeResult(2));
    CHECK(s.LastResult().kind == kWaitInvite);
    CHECK(s.LastResult().code == 2);
    CHECK(s.LastResult().targetId == 0);
    CHECK(s.Waits().size() == 1);
    CHECK(s.AttributeResult(6));
    CHECK(s.LastResult().kind == kWaitWhisper);
    CHECK(s.LastResult().code == 6);
    CHECK(s.LastResult().targetId == 21);
    CHECK(s.LastResult().text == "w");
    CHECK(s.Waits().empty());

    // Whisper first: invite-only code 0 skips the whisper and picks the invite.
    s.AddWait(kWaitWhisper, 22, "x", 3100);
    s.AddWait(kWaitInvite, 0, "", 3101);
    CHECK(s.AttributeResult(0));
    CHECK(s.LastResult().kind == kWaitInvite);
    CHECK(s.LastResult().code == 0);
    CHECK(s.Waits().size() == 1);
    CHECK(s.Waits()[0].kind == kWaitWhisper);
    CHECK(s.AttributeResult(7));
    CHECK(s.LastResult().kind == kWaitWhisper);
    CHECK(s.LastResult().targetId == 22);
    CHECK(s.LastResult().text == "x");
    CHECK(s.Waits().empty());

    // Whisper first: THROTTLED(2) picks the earliest legal candidate, the whisper.
    s.AddWait(kWaitWhisper, 23, "y", 3200);
    s.AddWait(kWaitInvite, 0, "", 3201);
    CHECK(s.AttributeResult(2));
    CHECK(s.LastResult().kind == kWaitWhisper);
    CHECK(s.LastResult().targetId == 23);
    CHECK(s.LastResult().text == "y");
    CHECK(s.AttributeResult(1));
    CHECK(s.LastResult().kind == kWaitInvite);
    CHECK(s.LastResult().code == 1);
    CHECK(s.Waits().empty());
}

COA_TEST(RealIdStateAc24UnmatchedAndUnknownCodes) {
    // AC-24(4): any result code must not crash or miswrite state onto another request.
    Store s = ReadyStore();
    for (uint32_t code = 0; code <= 255; ++code) {
        CHECK(!s.AttributeResult(static_cast<uint8_t>(code)));
    }
    CHECK(s.Waits().empty());
    CHECK(s.LastResult().seq == 0);
    CHECK(s.LastResult().kind == 0);
    CHECK(s.LastResult().code == 0);
    CHECK(s.LastResult().targetId == 0);
    CHECK(s.LastResult().text.empty());

    s.AddWait(kWaitWhisper, 21, "w", 4000);
    for (uint8_t code : {uint8_t(0), uint8_t(1), uint8_t(3)}) {
        CHECK(!s.AttributeResult(code));
        CHECK(s.Waits().size() == 1);
        CHECK(s.Waits()[0].seq == 1);
        CHECK(s.Waits()[0].targetId == 21);
        CHECK(s.LastResult().seq == 0);
    }
    for (uint8_t code : {uint8_t(8), uint8_t(9), uint8_t(42), uint8_t(255)}) {
        CHECK(!s.AttributeResult(code));
        CHECK(s.Waits().size() == 1);
        CHECK(s.LastResult().seq == 0);
    }
    s.UpsertInvite(MakeInvite(5, "Ivy"));
    s.AddWait(kWaitRespond, 5, "", 4001);
    CHECK(!s.AttributeResult(0));
    CHECK(!s.AttributeResult(1));
    CHECK(s.Waits().size() == 2);

    // With only an invite wait, whisper-only codes do not match.
    Store inv;
    inv.StartSession(0);
    inv.SetFeature(true, 1);
    inv.AddWait(kWaitInvite, 0, "", 0);
    for (uint8_t code = 4; code <= 7; ++code) {
        CHECK(!inv.AttributeResult(code));
        CHECK(inv.Waits().size() == 1);
        CHECK(inv.LastResult().seq == 0);
    }

    // kWaitRemove never takes part in RESULT attribution.
    Store rem;
    rem.StartSession(0);
    rem.SetFeature(true, 1);
    rem.AddWait(kWaitRemove, 9, "", 0);
    for (uint8_t code = 0; code <= 7; ++code) {
        CHECK(!rem.AttributeResult(code));
    }
    CHECK(rem.Waits().size() == 1);
    CHECK(rem.LastResult().seq == 0);

    // A legal attribution advances resultSeq; unknown codes leave it alone.
    CHECK(s.AttributeResult(4));
    CHECK(s.LastResult().seq == 1);
    CHECK(s.LastResult().kind == kWaitWhisper);
    CHECK(s.LastResult().targetId == 21);
    CHECK(!s.AttributeResult(200));
    CHECK(s.LastResult().seq == 1);
    CHECK(s.Waits().size() == 1);
    CHECK(s.Waits()[0].kind == kWaitRespond);
}

COA_TEST(RealIdStateAc24ThrottledDoesNotProbe) {
    // AC-24(5) / AC-26: THROTTLED is attributed and reported only; no retry, no target probing.
    Store s = ReadyStore();
    s.SetList({MakeFriend(21, "Ann")}, {});
    const size_t friendsBefore = s.Friends().size();
    const size_t invitesBefore = s.Invites().size();
    s.AddWait(kWaitWhisper, 21, "spam", 5000);
    CHECK(s.AttributeResult(2));
    CHECK(s.Waits().empty());
    const ResultNotice r = s.LastResult();
    CHECK(r.kind == kWaitWhisper);
    CHECK(r.code == 2);
    CHECK(r.targetId == 21);
    CHECK(r.text == "spam");
    CHECK(s.Friends().size() == friendsBefore);
    CHECK(s.Invites().size() == invitesBefore);
    CHECK(s.Friends()[0].presenceId == 21);
    CHECK(s.Waits().empty());
    CHECK(!s.AttributeResult(2));
    CHECK(s.Waits().empty());
    CHECK(s.LastResult().seq == r.seq);
    CHECK(s.LastResult().code == 2);
    CHECK(s.Friends()[0].note.empty());
}

COA_TEST(RealIdStateCode3FriendLimit) {
    Store s;
    s.StartSession(0);
    s.SetFeature(true, 1);
    std::vector<FriendRecord> friends;
    for (uint32_t i = 1; i <= 99; ++i) {
        friends.push_back(MakeFriend(i, "F"));
    }
    s.SetList(friends, {MakeInvite(5, "Ivy")});
    s.AddWait(kWaitInvite, 0, "", 0);
    s.AddWait(kWaitRespond, 5, "", 1);
    CHECK(s.Friends().size() == 99);
    CHECK(!s.AttributeResult(3));
    CHECK(s.Waits().size() == 2);
    CHECK(s.LastResult().seq == 0);
    CHECK(!s.AttributeResult(3));
    CHECK(s.Waits().size() == 2);

    // At 100 friends the earliest of Invite/Respond wins (skipping the whisper).
    friends.push_back(MakeFriend(100, "F100"));
    s.SetList(friends, {MakeInvite(5, "Ivy")});
    CHECK(s.Friends().size() == 100);
    s.AddWait(kWaitWhisper, 1, "w", 2);
    CHECK(s.AttributeResult(3));
    CHECK(s.LastResult().kind == kWaitInvite);
    CHECK(s.LastResult().code == 3);
    CHECK(s.LastResult().targetId == 0);
    CHECK(s.Waits().size() == 2);
    CHECK(s.Waits()[0].kind == kWaitRespond);
    CHECK(s.Waits()[1].kind == kWaitWhisper);
    CHECK(s.AttributeResult(3));
    CHECK(s.LastResult().kind == kWaitRespond);
    CHECK(s.LastResult().code == 3);
    CHECK(s.LastResult().targetId == 5);
    CHECK(s.Waits().size() == 1);
    CHECK(s.Waits()[0].kind == kWaitWhisper);
    CHECK(!s.AttributeResult(3));
    CHECK(s.Waits().size() == 1);
    CHECK(s.AttributeResult(4));
    CHECK(s.LastResult().kind == kWaitWhisper);
    CHECK(s.Waits().empty());

    // 101 friends is allowed too.
    Store more;
    more.StartSession(0);
    more.SetFeature(true, 1);
    std::vector<FriendRecord> big;
    for (uint32_t i = 1; i <= 101; ++i) {
        big.push_back(MakeFriend(i, "F"));
    }
    more.SetList(big, {});
    more.AddWait(kWaitRespond, 7, "", 0);
    CHECK(more.AttributeResult(3));
    CHECK(more.LastResult().kind == kWaitRespond);
    CHECK(more.LastResult().targetId == 7);
}

COA_TEST(RealIdStateTickExpiryAndLateResult) {
    Store s;
    s.StartSession(0);
    s.SetFeature(true, 1);
    s.AddWait(kWaitWhisper, 21, "old", 1000);
    CHECK(s.Waits().size() == 1);
    CHECK(!s.Tick(1000));
    CHECK(!s.Tick(5999));
    CHECK(!s.Waits()[0].expired);
    CHECK(s.Tick(6000)); // 1000 + 5000
    CHECK(s.Waits()[0].expired);
    CHECK(!s.Tick(6000)); // nothing new
    s.AddWait(kWaitInvite, 0, "", 6000);
    CHECK(s.Waits().size() == 2);
    CHECK(!s.Tick(6999));
    CHECK(!s.Tick(10999));
    CHECK(!s.Waits()[1].expired);
    CHECK(s.Tick(11000)); // 6000 + 5000
    CHECK(s.Waits()[1].expired);
    CHECK(s.Waits().size() == 2);
    CHECK(!s.Tick(11000));
    CHECK(!s.Tick(30999)); // elapsed 29999 / 24999: not purged yet
    CHECK(s.Waits().size() == 2);
    CHECK(s.Tick(31000)); // 1000 + 30000
    CHECK(s.Waits().size() == 1);
    CHECK(s.Waits()[0].kind == kWaitInvite);
    CHECK(s.Tick(36000)); // 6000 + 30000
    CHECK(s.Waits().empty());
    CHECK(!s.Tick(37000));

    // After the 5s expiry the wait still attributes a late RESULT (within 30s).
    Store late;
    late.StartSession(0);
    late.SetFeature(true, 1);
    late.AddWait(kWaitWhisper, 21, "late", 100);
    CHECK(late.Tick(5100));
    CHECK(late.Waits().size() == 1);
    CHECK(late.Waits()[0].expired);
    CHECK(!late.Tick(30099));
    CHECK(late.AttributeResult(5));
    CHECK(late.Waits().empty());
    CHECK(late.LastResult().kind == kWaitWhisper);
    CHECK(late.LastResult().code == 5);
    CHECK(late.LastResult().targetId == 21);
    CHECK(late.LastResult().text == "late");
    CHECK(late.LastResult().seq == 1);

    // A live request outranks an expired one, and the stale ticket is spent with the answer (AC-24).
    Store starve;
    starve.StartSession(0);
    starve.SetFeature(true, 1);
    starve.AddWait(kWaitWhisper, 21, "first", 0);
    CHECK(starve.Tick(5000));
    starve.AddWait(kWaitWhisper, 22, "second", 6000);
    CHECK(starve.AttributeResult(4));
    CHECK(starve.LastResult().targetId == 22);
    CHECK(starve.LastResult().text == "second");
    CHECK(starve.Waits().empty());

    // With no live ticket left the newest expired one answers; the older stale ticket goes with it.
    Store stale;
    stale.StartSession(0);
    stale.SetFeature(true, 1);
    stale.AddWait(kWaitWhisper, 21, "dropped", 0);
    stale.AddWait(kWaitWhisper, 22, "offline", 1000);
    CHECK(stale.Tick(6000));
    CHECK(stale.Waits().size() == 2);
    CHECK(stale.AttributeResult(4));
    CHECK(stale.LastResult().targetId == 22);
    CHECK(stale.LastResult().text == "offline");
    CHECK(stale.Waits().empty());

    // A wait purged after 30s no longer attributes.
    Store gone;
    gone.StartSession(0);
    gone.SetFeature(true, 1);
    gone.AddWait(kWaitWhisper, 21, "gone", 0);
    CHECK(gone.Tick(30000));
    CHECK(gone.Waits().empty());
    CHECK(!gone.AttributeResult(4));
    CHECK(gone.LastResult().seq == 0);

    // 32-bit time wrap: start 0xFFFFFF00.
    Store wrap;
    wrap.StartSession(0);
    wrap.SetFeature(true, 1);
    wrap.AddWait(kWaitInvite, 0, "", 0xFFFFFF00ULL);
    CHECK(!wrap.Tick(4743ULL));
    CHECK(wrap.Tick(4744ULL));
    CHECK(wrap.Waits()[0].expired);
    CHECK(wrap.Waits().size() == 1);
    CHECK(!wrap.Tick(29743ULL));
    CHECK(wrap.Tick(29744ULL));
    CHECK(wrap.Waits().empty());
}

COA_TEST(RealIdStateEraseClearsOwnWaitsOnly) {
    Store s = ReadyStore();
    s.SetList({MakeFriend(10, "Ann"), MakeFriend(11, "Bob")}, {MakeInvite(5, "Ivy"), MakeInvite(6, "Jay")});
    s.AddWait(kWaitRespond, 5, "", 100);
    s.AddWait(kWaitRespond, 6, "", 101);
    s.AddWait(kWaitInvite, 0, "", 102);
    s.AddWait(kWaitRemove, 10, "", 103);
    s.AddWait(kWaitRemove, 11, "", 104);
    s.AddWait(kWaitWhisper, 10, "hi", 105);
    s.AddWait(kWaitRespond, 5, "", 106);

    s.EraseInvite(5);
    CHECK(s.Invites().size() == 1);
    CHECK(s.Invites()[0].inviteId == 6);
    CHECK(s.Waits().size() == 5);
    for (const Wait& w : s.Waits()) {
        CHECK(!(w.kind == kWaitRespond && w.targetId == 5));
    }
    CHECK(s.Waits()[0].seq == 2);
    CHECK(s.Waits()[1].seq == 3);
    CHECK(s.Waits()[2].seq == 4);
    CHECK(s.Waits()[3].seq == 5);
    CHECK(s.Waits()[4].seq == 6);

    s.EraseInvite(999);
    CHECK(s.Waits().size() == 5);

    s.EraseFriend(10);
    CHECK(s.Friends().size() == 1);
    CHECK(s.Friends()[0].presenceId == 11);
    CHECK(s.Waits().size() == 4);
    for (const Wait& w : s.Waits()) {
        CHECK(!(w.kind == kWaitRemove && w.targetId == 10));
    }
    CHECK(s.Waits()[0].seq == 2);
    CHECK(s.Waits()[1].seq == 3);
    CHECK(s.Waits()[2].seq == 5);
    CHECK(s.Waits()[3].seq == 6);
    CHECK(s.Waits()[3].kind == kWaitWhisper);
    s.EraseFriend(999);
    CHECK(s.Waits().size() == 4);

    // Echo settles only the earliest whisper wait with the exact target + text.
    Store echo;
    echo.StartSession(0);
    echo.SetFeature(true, 1);
    echo.AddWait(kWaitWhisper, 10, "dup", 0);
    echo.AddWait(kWaitWhisper, 10, "dup", 1);
    echo.AddWait(kWaitWhisper, 11, "dup", 2);
    echo.OnWhisper(10, 0, "dup");
    CHECK(echo.Waits().size() == 3);
    echo.OnWhisper(10, 1, "dup!");
    CHECK(echo.Waits().size() == 3);
    echo.OnWhisper(10, 1, "dup");
    CHECK(echo.Waits().size() == 2);
    CHECK(echo.Waits()[0].seq == 2);
    CHECK(echo.Waits()[0].targetId == 10);
    CHECK(echo.Waits()[1].seq == 3);
    echo.OnWhisper(10, 1, "dup");
    CHECK(echo.Waits().size() == 1);
    CHECK(echo.Waits()[0].targetId == 11);

    // Invalid kinds are not queued.
    echo.AddWait(0, 0, "", 10);
    echo.AddWait(9, 0, "", 11);
    CHECK(echo.Waits().size() == 1);
}

COA_TEST(RealIdStateSeqAndLocalResults) {
    Store s;
    s.StartSession(100);
    s.SetFeature(true, 3);
    s.AddWait(kWaitInvite, 0, "", 100);
    s.AddWait(kWaitWhisper, 21, "a", 101);
    s.AddWait(kWaitWhisper, 22, "b", 102);
    CHECK(s.Waits().size() == 3);
    CHECK(s.Waits()[0].seq == 1);
    CHECK(s.Waits()[1].seq == 2);
    CHECK(s.Waits()[2].seq == 3);
    CHECK(s.Waits()[0].sentAt == 100);
    CHECK(s.Waits()[1].sentAt == 101);
    CHECK(!s.Waits()[0].expired);

    // Local invalid target: kind=1/code=1/targetId=0, no wait consumed, result seq advances.
    CHECK(s.RecordLocalResult(kWaitInvite, 1));
    CHECK(s.LastResult().seq == 1);
    CHECK(s.LastResult().kind == kWaitInvite);
    CHECK(s.LastResult().code == 1);
    CHECK(s.LastResult().targetId == 0);
    CHECK(s.LastResult().text.empty());
    CHECK(s.Waits().size() == 3);
    CHECK(s.Waits()[0].seq == 1);

    CHECK(s.AttributeResult(2));
    CHECK(s.LastResult().seq == 2);
    CHECK(s.LastResult().kind == kWaitInvite);
    CHECK(s.LastResult().code == 2);
    CHECK(s.Waits().size() == 2);
    CHECK(s.Waits()[0].seq == 2);

    CHECK(s.AttributeResult(4));
    CHECK(s.LastResult().seq == 3);
    CHECK(s.LastResult().targetId == 21);
    CHECK(s.LastResult().text == "a");
    CHECK(s.Waits().size() == 1);
    CHECK(s.Waits()[0].seq == 3);

    CHECK(!s.AttributeResult(0));
    CHECK(s.LastResult().seq == 3);
    CHECK(s.Waits().size() == 1);
    CHECK(s.Waits()[0].seq == 3);

    s.AddWait(kWaitWhisper, 23, "c", 200);
    CHECK(s.Waits().size() == 2);
    CHECK(s.Waits()[1].seq == 4);

    s.OnWhisper(22, 1, "b");
    CHECK(s.Waits().size() == 1);
    CHECK(s.Waits()[0].seq == 4);
}

COA_TEST(RealIdStateGetStoreSingleton) {
    Store& a = GetStore();
    Store& b = GetStore();
    CHECK(&a == &b);
    a.Reset();
    CHECK(!a.SessionActive());
    CHECK(a.Friends().empty());
    CHECK(a.Waits().empty());
}
