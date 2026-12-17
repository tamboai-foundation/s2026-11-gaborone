#ifndef CONVERSATIONSERVICE_HPP
#define CONVERSATIONSERVICE_HPP

#include <algorithm>
#include <utility>
#include <vector>

#include <QVariantList>
#include <QVariantMap>

#include "models.h"
#include "services/TimeUtils.hpp"
#include "services/UserService.hpp"

// Conversation list and per-user settings (pin / mute / archive / read).
// A conversation is visible only to its members; the unread counter is
// derived from ConversationMember.lastReadAt.
class ConversationService {
public:
    enum class Flag { Pinned, Muted, Archived };

    static ConversationMember memberOf(int conversationId, int userId)
    {
        ConversationMember probe;
        auto rows = ConversationMember::tms.with(probe).filter(
            (probe.conversation == conversationId) && (probe.user == userId));
        if (rows.empty()) {
            return ConversationMember();
        }
        return rows.first_cp();
    }

    static bool isMember(int conversationId, int userId)
    {
        return !memberOf(conversationId, userId).key().empty();
    }

    static QVariantList listFor(int userId)
    {
        ConversationMember probe;
        auto rows = ConversationMember::tms.with(probe).filter(probe.user == userId);

        std::vector<std::pair<Conversation, ConversationMember>> entries;
        for (auto& row : rows) {
            Conversation conv = row.conversation.get();
            if (conv.isNull() || conv.key().empty()) {
                continue;
            }
            entries.emplace_back(conv, row);
        }

        std::sort(entries.begin(), entries.end(),
                  [](const std::pair<Conversation, ConversationMember>& a,
                     const std::pair<Conversation, ConversationMember>& b) {
                      if (ngoma::toBool(a.second.pinned) != ngoma::toBool(b.second.pinned)) {
                          return ngoma::toBool(a.second.pinned);
                      }
                      return ngoma::toMillis(a.first.updatedAt) > ngoma::toMillis(b.first.updatedAt);
                  });

        QVariantList list;
        for (auto& entry : entries) {
            list.append(toMap(entry.first, entry.second, userId));
        }
        return list;
    }

    static QVariantMap toMap(Conversation conv,
                             ConversationMember member, int userId)
    {
        QVariantMap map;
        map["id"] = conv.key().get();
        map["title"] = titleFor(conv, userId);
        map["unread"] = unreadCount(conv.key().get(), userId, member.lastReadAt);
        map["pinned"] = ngoma::toBool(member.pinned);
        map["muted"] = ngoma::toBool(member.muted);
        map["archived"] = ngoma::toBool(member.archived);
        return map;
    }

    // Creates a direct conversation when `title` matches an existing user
    // (reusing an existing one), otherwise a group conversation.
    static int create(int userId, const QString& title)
    {
        const QString name = title.trimmed();
        if (name.isEmpty()) {
            return 0;
        }

        User me = UserService::findById(userId);
        if (!UserService::isValid(me)) {
            return 0;
        }

        User other = UserService::findByName(name, userId);
        const bool isDirect = UserService::isValid(other);

        if (isDirect) {
            const int existing = directConversationWith(userId, other.key().get());
            if (existing > 0) {
                return existing;
            }
        }

        Conversation conv;
        conv.title = ngoma::dbText(name);
        conv.isGroup.set(!isDirect);
        conv.createdBy = me;
        conv.createdAt.set(ngoma::now());
        conv.updatedAt.set(ngoma::now());

        if (conv.save() == 0) {
            return 0;
        }

        addMember(conv, me);
        if (isDirect) {
            addMember(conv, other);
        }

        return conv.key().get();
    }

    static bool markRead(int conversationId, int userId)
    {
        ConversationMember member = memberOf(conversationId, userId);
        if (member.key().empty()) {
            return false;
        }
        member.lastReadAt.set(ngoma::now());
        return member.update() > 0;
    }

    static bool setPinned(int conversationId, int userId, bool value)
    {
        return setFlag(conversationId, userId, Flag::Pinned, value);
    }

    static bool setMuted(int conversationId, int userId, bool value)
    {
        return setFlag(conversationId, userId, Flag::Muted, value);
    }

    static bool setArchived(int conversationId, int userId, bool value)
    {
        return setFlag(conversationId, userId, Flag::Archived, value);
    }

private:
    static bool setFlag(int conversationId, int userId, Flag flag, bool value)
    {
        ConversationMember member = memberOf(conversationId, userId);
        if (member.key().empty()) {
            return false;
        }

        switch (flag) {
        case Flag::Pinned: member.pinned.set(value); break;
        case Flag::Muted: member.muted.set(value); break;
        case Flag::Archived: member.archived.set(value); break;
        }

        return member.update() > 0;
    }

    static void addMember(Conversation& conv, User& user)
    {
        ConversationMember member;
        member.conversation = conv;
        member.user = user;
        member.lastReadAt.set(ngoma::now());
        member.joinedAt.set(ngoma::now());
        member.save();
    }

    static int directConversationWith(int userId, int otherId)
    {
        ConversationMember probe;
        auto mine = ConversationMember::tms.with(probe).filter(probe.user == userId);

        for (auto& row : mine) {
            Conversation conv = row.conversation.get();
            if (conv.isNull() || conv.key().empty() || ngoma::toBool(conv.isGroup)) {
                continue;
            }

            ConversationMember memberProbe;
            auto members = ConversationMember::tms.with(memberProbe).filter(
                memberProbe.conversation == conv.key().get());
            if (members.size() != 2) {
                continue;
            }

            bool hasMe = false;
            bool hasOther = false;
            for (auto& member : members) {
                hasMe = hasMe || ngoma::refOf(member.user) == userId;
                hasOther = hasOther || ngoma::refOf(member.user) == otherId;
            }
            if (hasMe && hasOther) {
                return conv.key().get();
            }
        }

        return 0;
    }

    static QString titleFor(Conversation conv, int userId)
    {
        const QString title = ngoma::toQString(conv.title);
        if (!title.isEmpty()) {
            return title;
        }

        ConversationMember probe;
        auto members = ConversationMember::tms.with(probe).filter(
            probe.conversation == conv.key().get());
        for (auto& member : members) {
            if (ngoma::refOf(member.user) == userId) {
                continue;
            }
            const QString name = UserService::nameOf(ngoma::refOf(member.user));
            if (name != QStringLiteral("Utilisateur")) {
                return name;
            }
        }

        return QStringLiteral("Conversation");
    }

    static int unreadCount(int conversationId, int userId, const TimeField& lastReadAt)
    {
        if (lastReadAt.empty()) {
            return 0;
        }

        Message probe;
        auto messages = Message::tms.with(probe).filter(
            probe.conversation == conversationId);

        const qint64 readAt = ngoma::toMillis(lastReadAt);
        int count = 0;
        for (auto& message : messages) {
            if (ngoma::toBool(message.deleted) || ngoma::refOf(message.author) == userId) {
                continue;
            }
            if (ngoma::toMillis(message.time) > readAt) {
                count++;
            }
        }
        return count;
    }
};

#endif // CONVERSATIONSERVICE_HPP
