#ifndef INBOXSERVICE_HPP
#define INBOXSERVICE_HPP

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "models.h"

// ---------------------------------------------------------------------------
// InboxService - logique "inbox" du module Messagerie (Group 2).
//
// Interface conservee a l'identique de la proposition du coequipier.
// Implementation adaptee a la vraie API TModeler du projet :
//   - obj.save() / obj.del() au lieu de TModeler::insert / update / removeWhere
//   - Model::tms.get(id), Model::tms.with(m).filter(...)
//   - ModelField (conversation / user) au lieu de conversationId / userId
//   - TimeField au lieu des timestamps int64_t (conversion ms -> time_point)
//
// Unicite composite (TModeler ne la supporte pas) :
//   - (conversation, user) pour ConversationMember
//   - (message, user, emoji) pour Reaction
// Elle est verifiee ici, avant chaque insertion.
// ---------------------------------------------------------------------------
class InboxService {
public:
    // Horodatage Unix (ms) -> time_point TModeler.
    static std::chrono::system_clock::time_point fromMs(int64_t ms) {
        if (ms <= 0) {
            return TimeField::now();
        }
        return std::chrono::system_clock::time_point(std::chrono::milliseconds(ms));
    }

    // 1. Creer une conversation (1-a-1 ou groupe).
    Conversation createConversation(
        const std::string& title,
        bool isGroup,
        const std::vector<int64_t>& memberUserIds
    ) {
        if (memberUserIds.empty()) {
            throw std::invalid_argument("A conversation must have at least one member.");
        }

        // Eviter les doublons sur une discussion privee (1-a-1).
        if (!isGroup && memberUserIds.size() == 2) {
            auto existing = findDirectConversation(memberUserIds[0], memberUserIds[1]);
            if (existing.has_value()) {
                return existing.value();
            }
        }

        const auto now = TimeField::now();

        Conversation conv;
        conv.title = isGroup ? title : "";
        conv.isGroup = isGroup;
        conv.createdAt = now;
        conv.updatedAt = now;

        // createdBy = premier membre (le createur), sans changer la signature.
        User creator = User::tms.get(static_cast<int>(memberUserIds.front()));
        if (!creator.isNull()) {
            conv.createdBy = creator;
        }

        if (conv.save() == 0) {
            throw std::runtime_error("Failed to create conversation.");
        }

        for (int64_t uid : memberUserIds) {
            addMember(conv.key().get(), uid);
        }

        return conv;
    }

    // 2. Ajouter un membre a une conversation.
    ConversationMember addMember(int64_t conversationId, int64_t userId) {
        Conversation conv = Conversation::tms.get(static_cast<int>(conversationId));
        if (conv.isNull()) {
            throw std::invalid_argument("Conversation not found.");
        }

        User user = User::tms.get(static_cast<int>(userId));
        if (user.isNull()) {
            throw std::invalid_argument("User not found.");
        }

        // Unicite (conversation, user) : deja membre -> on renvoie l'existant.
        auto existing = findMembership(conversationId, userId);
        if (existing.has_value()) {
            return existing.value();
        }

        const auto now = TimeField::now();

        ConversationMember member;
        member.conversation = conv;
        member.user = user;
        member.lastReadAt = now;   // initialise a la date d'adhesion
        member.joinedAt = now;
        member.pinned = false;
        member.muted = false;
        member.archived = false;

        if (member.save() == 0) {
            throw std::runtime_error("Failed to add member.");
        }
        return member;
    }

    // 3. Retirer un membre (quitter ou exclure d'un groupe).
    bool removeMember(int64_t conversationId, int64_t userId) {
        auto existing = findMembership(conversationId, userId);
        if (!existing.has_value()) {
            return false;
        }
        return existing.value().del() > 0;
    }

    // 4. Marquer une conversation comme lue (lastReadAt).
    bool markRead(int64_t conversationId, int64_t userId, int64_t readTimestamp = 0) {
        auto existing = findMembership(conversationId, userId);
        if (!existing.has_value()) {
            return false;
        }
        ConversationMember member = existing.value();
        member.lastReadAt = fromMs(readTimestamp);
        return member.save() > 0;
    }

    // 5. Epingler / desepingler une conversation.
    bool setPinned(int64_t conversationId, int64_t userId, bool pinned) {
        auto existing = findMembership(conversationId, userId);
        if (!existing.has_value()) {
            return false;
        }
        ConversationMember member = existing.value();
        member.pinned = pinned;
        return member.save() > 0;
    }

    // 6. Mettre en sourdine / reactiver les notifications.
    bool setMuted(int64_t conversationId, int64_t userId, bool muted) {
        auto existing = findMembership(conversationId, userId);
        if (!existing.has_value()) {
            return false;
        }
        ConversationMember member = existing.value();
        member.muted = muted;
        return member.save() > 0;
    }

    // 7. Archiver / desarchiver une conversation.
    bool setArchived(int64_t conversationId, int64_t userId, bool archived) {
        auto existing = findMembership(conversationId, userId);
        if (!existing.has_value()) {
            return false;
        }
        ConversationMember member = existing.value();
        member.archived = archived;
        if (archived) {
            member.pinned = false;   // une conversation archivee n'est plus epinglee
        }
        return member.save() > 0;
    }

    // 8. Mettre a jour l'horodatage d'activite (appele par sendMessage).
    bool touchConversation(int64_t conversationId, int64_t activityTimestamp = 0) {
        Conversation conv = Conversation::tms.get(static_cast<int>(conversationId));
        if (conv.isNull()) {
            return false;
        }
        conv.updatedAt = fromMs(activityTimestamp);
        return conv.save() > 0;
    }

    // 9. Recuperer l'inbox triee (epinglees d'abord, puis plus recentes).
    std::vector<std::pair<Conversation, ConversationMember>> getUserInbox(
        int64_t userId,
        bool includeArchived = false
    ) {
        ConversationMember probe;
        auto memberships = ConversationMember::tms.with(probe).filter(
            probe.user == static_cast<int>(userId)
        );

        std::vector<std::pair<Conversation, ConversationMember>> inbox;
        inbox.reserve(memberships.size());

        for (auto& membership : memberships) {
            if (!includeArchived && membership.archived) {
                continue;
            }
            Conversation conv = Conversation::tms.get(membership.conversation.ref());
            if (!conv.isNull()) {
                inbox.emplace_back(conv, membership);
            }
        }

        std::sort(inbox.begin(), inbox.end(), [](const auto& a, const auto& b) {
            if (a.second.pinned != b.second.pinned) {
                return a.second.pinned.is();          // epinglees en haut
            }
            return a.first.updatedAt.time() > b.first.updatedAt.time();  // plus recentes ensuite
        });

        return inbox;
    }

private:
    std::optional<ConversationMember> findMembership(int64_t conversationId, int64_t userId) {
        ConversationMember probe;
        auto found = ConversationMember::tms.with(probe).filter(
            (probe.conversation == static_cast<int>(conversationId)) &&
            (probe.user == static_cast<int>(userId))
        );
        if (found.empty()) {
            return std::nullopt;
        }
        return found.first_cp();
    }

    std::optional<Conversation> findDirectConversation(int64_t userA, int64_t userB) {
        ConversationMember probe;
        auto memberships = ConversationMember::tms.with(probe).filter(
            probe.user == static_cast<int>(userA)
        );

        for (auto& membership : memberships) {
            Conversation conv = Conversation::tms.get(membership.conversation.ref());
            if (conv.isNull() || conv.isGroup) {
                continue;
            }
            if (findMembership(conv.key().get(), userB).has_value()) {
                return conv;
            }
        }
        return std::nullopt;
    }
};

#endif // INBOXSERVICE_HPP
