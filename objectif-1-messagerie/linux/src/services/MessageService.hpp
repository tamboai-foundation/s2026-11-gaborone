#ifndef MESSAGESERVICE_HPP
#define MESSAGESERVICE_HPP

#include <algorithm>
#include <vector>

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include "ReactionService.hpp"
#include "models.h"
#include "services/TimeUtils.hpp"

// Messages of a conversation, with aggregated reactions, shaped for QML:
// { id, conversationId, authorId, text, time, replyToId, reactions, edited, deleted }.
class MessageService {
public:
    static QVariantMap toMap(Message message)
    {
        QVariantMap map;
        map["id"] = message.key().get();
        map["conversationId"] = ngoma::refOf(message.conversation);
        map["authorId"] = ngoma::refOf(message.author);
        map["text"] = ngoma::toBool(message.deleted)
            ? QString()
            : ngoma::toQString(message.text);
        map["time"] = ngoma::toMillis(message.time);
        map["replyToId"] = message.replyTo.empty() ? 0 : ngoma::refOf(message.replyTo);
        map["reactions"] = reactionsOf(message.key().get());
        map["edited"] = ngoma::toBool(message.edited);
        map["deleted"] = ngoma::toBool(message.deleted);
        return map;
    }

    static QVariantMap reactionsOf(int messageId)
    {
        ReactionService service;
        QVariantMap map;
        for (auto& entry : service.countsOf(messageId)) {
            map[QString::fromStdString(entry.first)] = entry.second;
        }
        return map;
    }

    static QVariantList allMaps()
    {
        std::vector<Message> messages;
        for (auto& message : Message::tms.all()) {
            messages.push_back(message);
        }

        std::sort(messages.begin(), messages.end(),
                  [](const Message& a, const Message& b) {
                      return ngoma::toMillis(a.time) < ngoma::toMillis(b.time);
                  });

        QVariantList list;
        for (auto& message : messages) {
            list.append(toMap(message));
        }
        return list;
    }

    static QVariantList mapsFor(int conversationId)
    {
        Message probe;
        auto messages = Message::tms.with(probe).filter(
            probe.conversation == conversationId);

        std::sort(messages.begin(), messages.end(),
                  [](const Message& a, const Message& b) {
                      return ngoma::toMillis(a.time) < ngoma::toMillis(b.time);
                  });

        QVariantList list;
        for (auto& message : messages) {
            list.append(toMap(message));
        }
        return list;
    }

    // Latest non-deleted message of a conversation, invalid QVariant when none.
    static QVariant lastMessage(int conversationId)
    {
        Message probe;
        auto messages = Message::tms.with(probe).filter(
            probe.conversation == conversationId);

        Message latest;
        for (auto& message : messages) {
            if (ngoma::toBool(message.deleted)) {
                continue;
            }
            if (latest.key().empty() || ngoma::toMillis(message.time) > ngoma::toMillis(latest.time)) {
                latest = message;
            }
        }

        if (latest.key().empty()) {
            return QVariant::fromValue<QObject*>(nullptr);
        }
        return toMap(latest);
    }

    static int send(int conversationId, int authorId, const QString& text, int replyToId)
    {
        const QString body = text.trimmed();
        if (body.isEmpty()) {
            return 0;
        }

        Conversation conversation = Conversation::tms.get(conversationId);
        User author = User::tms.get(authorId);
        if (conversation.isNull() || author.isNull()) {
            return 0;
        }

        Message message;
        message.conversation = conversation;
        message.author = author;
        message.text = ngoma::dbText(body);
        message.time.set(ngoma::now());
        message.edited.set(false);
        message.deleted.set(false);

        if (replyToId > 0) {
            Message parent = Message::tms.get(replyToId);
            if (!parent.isNull()) {
                message.replyTo = parent;
            }
        }

        if (message.save() == 0) {
            return 0;
        }

        conversation.updatedAt.set(ngoma::now());
        conversation.update();

        return message.key().get();
    }

    static bool edit(int messageId, int authorId, const QString& text)
    {
        Message message = Message::tms.get(messageId);
        if (message.isNull() || ngoma::toBool(message.deleted)
            || ngoma::refOf(message.author) != authorId) {
            return false;
        }

        const QString body = text.trimmed();
        if (body.isEmpty()) {
            return false;
        }

        message.text = ngoma::dbText(body);
        message.edited.set(true);
        return message.update() > 0;
    }

    // Soft deletion: the text is cleared and the message stays in place.
    static bool remove(int messageId, int authorId)
    {
        Message message = Message::tms.get(messageId);
        if (message.isNull() || ngoma::toBool(message.deleted)
            || ngoma::refOf(message.author) != authorId) {
            return false;
        }

        // TModeler skips empty strings in UPDATE, so a blank space is stored
        // and hidden by toMap() when the message is deleted.
        message.text = " ";
        message.deleted.set(true);
        return message.update() > 0;
    }

    static bool toggleReaction(int messageId, int userId, const QString& emoji)
    {
        if (emoji.isEmpty()) {
            return false;
        }

        ReactionService service;
        try {
            return service.toggleReaction(messageId, userId, emoji.toStdString());
        } catch (...) {
            return false;
        }
    }
};

#endif // MESSAGESERVICE_HPP
