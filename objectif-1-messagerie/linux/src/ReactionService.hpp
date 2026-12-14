#ifndef REACTIONSERVICE_HPP
#define REACTIONSERVICE_HPP

#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "models.h"

// ---------------------------------------------------------------------------
// ReactionService - reactions (emoji) sur les messages.
// Unicite composite (message, user, emoji) : TModeler ne la supporte pas,
// elle est verifiee ici avant chaque insertion.
// ---------------------------------------------------------------------------
class ReactionService {
public:
    // Ajoute une reaction. Si (message, user, emoji) existe deja, on la renvoie.
    Reaction addReaction(int64_t messageId, int64_t userId, const std::string& emoji) {
        if (emoji.empty()) {
            throw std::invalid_argument("Emoji is required.");
        }

        Message message = Message::tms.get(static_cast<int>(messageId));
        if (message.isNull()) {
            throw std::invalid_argument("Message not found.");
        }
        if (message.deleted.is()) {
            throw std::invalid_argument("Cannot react to a deleted message.");
        }

        User user = User::tms.get(static_cast<int>(userId));
        if (user.isNull()) {
            throw std::invalid_argument("User not found.");
        }

        auto existing = findReaction(messageId, userId, emoji);
        if (existing.has_value()) {
            return existing.value();
        }

        Reaction reaction;
        reaction.message = message;
        reaction.user = user;
        reaction.emoji = emoji;
        reaction.createdAt = TimeField::now();

        if (reaction.save() == 0) {
            throw std::runtime_error("Failed to add reaction.");
        }
        return reaction;
    }

    // Retire la reaction de cet utilisateur avec cet emoji.
    bool removeReaction(int64_t messageId, int64_t userId, const std::string& emoji) {
        auto existing = findReaction(messageId, userId, emoji);
        if (!existing.has_value()) {
            return false;
        }
        return existing.value().del() > 0;
    }

    // Bascule : ajoute si absente, retire si presente.
    // Renvoie true si la reaction existe apres l'appel (ajoutee).
    bool toggleReaction(int64_t messageId, int64_t userId, const std::string& emoji) {
        if (findReaction(messageId, userId, emoji).has_value()) {
            removeReaction(messageId, userId, emoji);
            return false;
        }
        addReaction(messageId, userId, emoji);
        return true;
    }

    // Toutes les reactions d'un message.
    std::vector<Reaction> reactionsOf(int64_t messageId) {
        Reaction probe;
        auto found = Reaction::tms.with(probe).filter(
            probe.message == static_cast<int>(messageId)
        );

        std::vector<Reaction> list;
        for (auto& r : found) {
            list.push_back(r);
        }
        return list;
    }

    // Compteurs par emoji : un emoji -> nombre de reactions.
    std::map<std::string, int> countsOf(int64_t messageId) {
        std::map<std::string, int> counts;
        for (auto& r : reactionsOf(messageId)) {
            counts[r.emoji.get()]++;
        }
        return counts;
    }

private:
    std::optional<Reaction> findReaction(int64_t messageId, int64_t userId, const std::string& emoji) {
        Reaction probe;
        auto found = Reaction::tms.with(probe).filter(
            (probe.message == static_cast<int>(messageId)) &&
            (probe.user == static_cast<int>(userId)) &&
            (probe.emoji == emoji)
        );
        if (found.empty()) {
            return std::nullopt;
        }
        return found.first_cp();
    }
};

#endif // REACTIONSERVICE_HPP
