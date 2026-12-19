#ifndef COA_SOURCE_MODULES_REALID_REALIDPROTOCOL_H
#define COA_SOURCE_MODULES_REALID_REALIDPROTOCOL_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class CDataStore;

// RealID friends wire format (TECHNICAL.md §2): 16 opcodes kept in CoA::Packets' custom table only. str = u32 length
// plus raw UTF-8 bytes (no terminator); all fields little-endian. Decoders are atomic: false leaves the output alone.
namespace CoA::RealId {
    inline constexpr uint16_t CMSG_REALID_HELLO = 0x5EA;
    inline constexpr uint16_t CMSG_REALID_INVITE = 0x5EB;
    inline constexpr uint16_t CMSG_REALID_INVITE_RESPOND = 0x5EC;
    inline constexpr uint16_t CMSG_REALID_REMOVE = 0x5ED;
    inline constexpr uint16_t CMSG_REALID_SET_NOTE = 0x5EE;
    inline constexpr uint16_t CMSG_REALID_WHISPER = 0x5EF;
    inline constexpr uint16_t SMSG_REALID_WHISPER = 0x5CF;
    inline constexpr uint16_t SMSG_REALID_RESULT = 0x5D0;
    inline constexpr uint16_t SMSG_REALID_FRIEND_UPDATE = 0x5D6;
    inline constexpr uint16_t SMSG_REALID_FRIEND_REMOVED = 0x5D7;
    inline constexpr uint16_t SMSG_REALID_INVITE_ADDED = 0x5D8;
    inline constexpr uint16_t SMSG_REALID_INVITE_REMOVED = 0x5D9;
    inline constexpr uint16_t SMSG_REALID_FEATURE = 0x5F0;
    inline constexpr uint16_t SMSG_REALID_LIST = 0x5F1;

    inline constexpr uint32_t kMaxStringBytes = 4096;
    inline constexpr uint32_t kMaxFriends = 128;
    inline constexpr uint32_t kMaxInvites = 64;

    struct FriendRecord {
        uint32_t presenceId = 0;
        std::string displayName, note;
        bool online = false;
        uint64_t guid = 0;
        std::string charName;
        uint8_t classId = 0, raceId = 0, level = 0;
        uint32_t zoneId = 0;
        uint8_t flags = 0, team = 0;

        bool Afk() const { return (flags & 1) != 0; }
        bool Dnd() const { return (flags & 2) != 0; }
    };

    struct Invite {
        uint32_t inviteId = 0;
        std::string displayName, note;
        uint32_t sentTime = 0;
    };

    struct FeaturePacket {
        uint8_t enabled = 0;
        uint32_t ownAccountId = 0;
    };

    struct ListPacket {
        std::vector<FriendRecord> friends;
        std::vector<Invite> invites;
    };

    struct WhisperPacket {
        uint32_t presenceId = 0;
        uint8_t direction = 0;
        std::string text;
    };

    bool DecodeFeature(const CDataStore& msg, FeaturePacket& out);
    bool DecodeList(const CDataStore& msg, ListPacket& out);
    bool DecodeFriendUpdate(const CDataStore& msg, FriendRecord& out);
    bool DecodeFriendRemoved(const CDataStore& msg, uint32_t& presenceId);
    bool DecodeInviteAdded(const CDataStore& msg, Invite& out);
    bool DecodeInviteRemoved(const CDataStore& msg, uint32_t& inviteId);
    bool DecodeWhisper(const CDataStore& msg, WhisperPacket& out);
    bool DecodeResult(const CDataStore& msg, uint8_t& code);

    void SendHello();
    void SendInvite(const std::string& target, const std::string& note);
    void SendInviteRespond(uint32_t inviteId, bool accept);
    void SendRemove(uint32_t presenceId);
    void SendSetNote(uint32_t presenceId, const std::string& note);
    void SendWhisper(uint32_t presenceId, const std::string& text);

    size_t CountCodePoints(const std::string& utf8);
    std::string TruncateCodePoints(const std::string& utf8, size_t maxCodePoints);
    bool IsValidTarget(const std::string& target);
}

#endif
