// RealID friends wire protocol (see RealIdProtocol.h): atomic decoders plus u32-length-prefixed senders.
#include "CoA/Source/Modules/RealId/RealIdProtocol.h"
#include "CoA/Source/Runtime/Logger.h"
#include "CoA/Source/Runtime/Packet.h"
#include "CoA/Source/Runtime/Read.h"
#include <cstdio>
#include <unordered_set>
#include <utility>

namespace CoA::RealId {
    namespace {
        // Decoding walks a private non-owning view so the caller's CDataStore stays untouched.
        CDataStore View(const CDataStore& msg) {
            const uint32_t base = msg.m_base <= msg.m_size ? msg.m_base : msg.m_size;
            const uint32_t size = msg.m_size - base;
            uint8_t* data = msg.m_data && size ? msg.m_data + base : nullptr;
            CDataStore view(data, size);
            view.m_read = msg.m_read > msg.m_size ? size + 1 : (msg.m_read > base ? msg.m_read - base : 0);
            return view;
        }

        void Drop(const char* name, uint16_t opcode, const CDataStore& msg) {
            char line[160];
            std::snprintf(line, sizeof(line), "RealId: drop malformed %s (opcode 0x%X, len %u)", name, static_cast<unsigned>(opcode), msg.m_size);
            CoA::Logger::Write(CoA::Logger::Warning, line);
        }

        bool Need(CDataStore* msg, uint64_t bytes) {
            if (CoA::Read::Failed(msg)) {
                return false;
            }
            if (static_cast<uint64_t>(CoA::Read::Remaining(msg)) < bytes) {
                msg->m_read = msg->m_size + 1;
                return false;
            }
            return true;
        }

        bool ReadU8(CDataStore* msg, uint8_t& out) {
            if (!Need(msg, 1)) {
                return false;
            }
            out = CoA::Read::U8(msg);
            return true;
        }

        bool ReadU32(CDataStore* msg, uint32_t& out) {
            if (!Need(msg, 4)) {
                return false;
            }
            out = CoA::Read::U32(msg);
            return true;
        }

        bool ReadU64(CDataStore* msg, uint64_t& out) {
            if (!Need(msg, 8)) {
                return false;
            }
            out = CoA::Read::U64(msg);
            return true;
        }

        bool ReadStr(CDataStore* msg, std::string& out) {
            if (!Need(msg, 4)) {
                return false;
            }
            const uint32_t length = CoA::Read::U32(msg);
            if (length > kMaxStringBytes || length > CoA::Read::Remaining(msg)) {
                return false;
            }
            std::string text(length, '\0');
            if (length) {
                msg->GetData(&text[0], length);
            }
            if (CoA::Read::Failed(msg)) {
                return false;
            }
            out = std::move(text);
            return true;
        }

        bool ReadRecord(CDataStore* msg, FriendRecord& out) {
            FriendRecord rec;
            uint8_t online = 0;
            if (!ReadU32(msg, rec.presenceId) || !ReadStr(msg, rec.displayName) || !ReadStr(msg, rec.note) || !ReadU8(msg, online) || online > 1) {
                return false;
            }
            rec.online = online != 0;
            if (rec.online) {
                if (!ReadU64(msg, rec.guid) || !ReadStr(msg, rec.charName) || !ReadU8(msg, rec.classId) || !ReadU8(msg, rec.raceId)
                    || !ReadU8(msg, rec.level) || !ReadU32(msg, rec.zoneId) || !ReadU8(msg, rec.flags) || !ReadU8(msg, rec.team) || rec.team > 2) {
                    return false;
                }
            }
            out = std::move(rec);
            return true;
        }

        bool ReadInvite(CDataStore* msg, Invite& out) {
            Invite inv;
            if (!ReadU32(msg, inv.inviteId) || !ReadStr(msg, inv.displayName) || !ReadStr(msg, inv.note) || !ReadU32(msg, inv.sentTime)) {
                return false;
            }
            out = std::move(inv);
            return true;
        }

        void WriteStr(CoA::Packet& packet, const std::string& text) {
            packet.U32(static_cast<uint32_t>(text.size()));
            if (!text.empty()) {
                packet.Data(text.data(), static_cast<uint32_t>(text.size()));
            }
        }

        // A lead byte only claims its fixed width when the whole sequence is well-formed; anything else costs one byte.
        size_t StepCodePoint(const std::string& s, size_t i) {
            const unsigned char c = static_cast<unsigned char>(s[i]);
            if (c < 0x80) {
                return 1;
            }
            size_t length = 0;
            uint32_t cp = 0;
            if (c >= 0xC2 && c <= 0xDF) {
                length = 2;
                cp = c & 0x1F;
            } else if (c >= 0xE0 && c <= 0xEF) {
                length = 3;
                cp = c & 0x0F;
            } else if (c >= 0xF0 && c <= 0xF4) {
                length = 4;
                cp = c & 0x07;
            } else {
                return 1;
            }
            if (i + length > s.size()) {
                return 1;
            }
            for (size_t k = 1; k < length; ++k) {
                const unsigned char cc = static_cast<unsigned char>(s[i + k]);
                if ((cc & 0xC0) != 0x80) {
                    return 1;
                }
                cp = (cp << 6) | (cc & 0x3F);
            }
            if (length == 2 && cp < 0x80) {
                return 1;
            }
            if (length == 3 && (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF))) {
                return 1;
            }
            if (length == 4 && (cp < 0x10000 || cp > 0x10FFFF)) {
                return 1;
            }
            return length;
        }
    }

    bool DecodeFeature(const CDataStore& msg, FeaturePacket& out) {
        CDataStore m = View(msg);
        FeaturePacket tmp;
        uint8_t enabled = 0;
        if (!ReadU8(&m, enabled) || enabled > 1 || !ReadU32(&m, tmp.ownAccountId)) {
            Drop("SMSG_REALID_FEATURE", SMSG_REALID_FEATURE, msg);
            return false;
        }
        tmp.enabled = enabled;
        out = tmp;
        return true;
    }

    bool DecodeList(const CDataStore& msg, ListPacket& out) {
        CDataStore m = View(msg);
        ListPacket tmp;
        uint32_t count = 0;
        if (!ReadU32(&m, count) || count > kMaxFriends || count * 9u > CoA::Read::Remaining(&m)) {
            Drop("SMSG_REALID_LIST", SMSG_REALID_LIST, msg);
            return false;
        }
        std::unordered_set<uint32_t> seenFriends;
        for (uint32_t i = 0; i < count; ++i) {
            FriendRecord rec;
            if (!ReadRecord(&m, rec)) {
                Drop("SMSG_REALID_LIST", SMSG_REALID_LIST, msg);
                return false;
            }
            if (seenFriends.insert(rec.presenceId).second) {
                tmp.friends.push_back(std::move(rec));
            }
        }
        uint32_t inviteCount = 0;
        if (!ReadU32(&m, inviteCount) || inviteCount > kMaxInvites || inviteCount * 12u > CoA::Read::Remaining(&m)) {
            Drop("SMSG_REALID_LIST", SMSG_REALID_LIST, msg);
            return false;
        }
        std::unordered_set<uint32_t> seenInvites;
        for (uint32_t i = 0; i < inviteCount; ++i) {
            Invite inv;
            if (!ReadInvite(&m, inv)) {
                Drop("SMSG_REALID_LIST", SMSG_REALID_LIST, msg);
                return false;
            }
            if (seenInvites.insert(inv.inviteId).second) {
                tmp.invites.push_back(std::move(inv));
            }
        }
        out = std::move(tmp);
        return true;
    }

    bool DecodeFriendUpdate(const CDataStore& msg, FriendRecord& out) {
        CDataStore m = View(msg);
        if (!ReadRecord(&m, out)) {
            Drop("SMSG_REALID_FRIEND_UPDATE", SMSG_REALID_FRIEND_UPDATE, msg);
            return false;
        }
        return true;
    }

    bool DecodeFriendRemoved(const CDataStore& msg, uint32_t& presenceId) {
        CDataStore m = View(msg);
        uint32_t value = 0;
        if (!ReadU32(&m, value)) {
            Drop("SMSG_REALID_FRIEND_REMOVED", SMSG_REALID_FRIEND_REMOVED, msg);
            return false;
        }
        presenceId = value;
        return true;
    }

    bool DecodeInviteAdded(const CDataStore& msg, Invite& out) {
        CDataStore m = View(msg);
        if (!ReadInvite(&m, out)) {
            Drop("SMSG_REALID_INVITE_ADDED", SMSG_REALID_INVITE_ADDED, msg);
            return false;
        }
        return true;
    }

    bool DecodeInviteRemoved(const CDataStore& msg, uint32_t& inviteId) {
        CDataStore m = View(msg);
        uint32_t value = 0;
        if (!ReadU32(&m, value)) {
            Drop("SMSG_REALID_INVITE_REMOVED", SMSG_REALID_INVITE_REMOVED, msg);
            return false;
        }
        inviteId = value;
        return true;
    }

    bool DecodeWhisper(const CDataStore& msg, WhisperPacket& out) {
        CDataStore m = View(msg);
        WhisperPacket tmp;
        uint8_t direction = 0;
        if (!ReadU32(&m, tmp.presenceId) || !ReadU8(&m, direction) || direction > 1 || !ReadStr(&m, tmp.text)) {
            Drop("SMSG_REALID_WHISPER", SMSG_REALID_WHISPER, msg);
            return false;
        }
        tmp.direction = direction;
        out = std::move(tmp);
        return true;
    }

    bool DecodeResult(const CDataStore& msg, uint8_t& code) {
        CDataStore m = View(msg);
        uint8_t value = 0;
        if (!ReadU8(&m, value) || value > 7) {
            Drop("SMSG_REALID_RESULT", SMSG_REALID_RESULT, msg);
            return false;
        }
        code = value;
        return true;
    }

    void SendHello() {
        CoA::Packet(CMSG_REALID_HELLO).Send();
    }

    void SendInvite(const std::string& target, const std::string& note) {
        CoA::Packet packet(CMSG_REALID_INVITE);
        WriteStr(packet, target);
        WriteStr(packet, note);
        packet.Send();
    }

    void SendInviteRespond(uint32_t inviteId, bool accept) {
        CoA::Packet(CMSG_REALID_INVITE_RESPOND).U32(inviteId).U8(accept ? 1 : 0).Send();
    }

    void SendRemove(uint32_t presenceId) {
        CoA::Packet(CMSG_REALID_REMOVE).U32(presenceId).Send();
    }

    void SendSetNote(uint32_t presenceId, const std::string& note) {
        CoA::Packet packet(CMSG_REALID_SET_NOTE);
        packet.U32(presenceId);
        WriteStr(packet, note);
        packet.Send();
    }

    void SendWhisper(uint32_t presenceId, const std::string& text) {
        CoA::Packet packet(CMSG_REALID_WHISPER);
        packet.U32(presenceId);
        WriteStr(packet, text);
        packet.Send();
    }

    size_t CountCodePoints(const std::string& utf8) {
        size_t count = 0;
        for (size_t i = 0; i < utf8.size();) {
            i += StepCodePoint(utf8, i);
            ++count;
        }
        return count;
    }

    std::string TruncateCodePoints(const std::string& utf8, size_t maxCodePoints) {
        size_t i = 0;
        for (size_t count = 0; i < utf8.size() && count < maxCodePoints; ++count) {
            i += StepCodePoint(utf8, i);
        }
        return utf8.substr(0, i);
    }

    bool IsValidTarget(const std::string& target) {
        if (target.empty()) {
            return false;
        }
        if (target.find('@') != std::string::npos) {
            return true;
        }
        if (target.size() > 10) {
            return false;
        }
        uint64_t value = 0;
        for (const char ch : target) {
            if (ch < '0' || ch > '9') {
                return false;
            }
            value = value * 10 + static_cast<uint64_t>(ch - '0');
        }
        return value >= 1 && value <= 4294967295ULL;
    }
}
