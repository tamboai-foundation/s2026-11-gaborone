#ifndef NGOMABRIDGE_H
#define NGOMABRIDGE_H

#include <QObject>
#include <QtQml/qqmlregistration.h>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <QString>

#include "services/AuthService.hpp"

// QML singleton ("Bridge") backed by the TModeler models.
// It exposes the same properties and functions as the former MockBridge.qml,
// so the screens only have to rename the singleton.
class NgomaBridge : public QObject
{
    Q_OBJECT
    // Exposed to QML as the `Bridge` singleton.
    QML_NAMED_ELEMENT(Bridge)
    QML_SINGLETON

    Q_PROPERTY(QVariant user READ user NOTIFY userChanged)
    Q_PROPERTY(int me READ me NOTIFY userChanged)
    Q_PROPERTY(QVariantList conversations READ conversations NOTIFY conversationsChanged)
    Q_PROPERTY(QVariantList messages READ messages NOTIFY messagesChanged)
    Q_PROPERTY(QVariantList posts READ posts NOTIFY postsChanged)
    Q_PROPERTY(QVariantList comments READ comments NOTIFY commentsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit NgomaBridge(QObject* parent = nullptr);

    QVariant user() const;
    int me() const;

    QVariantList conversations();
    QVariantList messages();
    QVariantList posts();
    QVariantList comments();

    QString lastError() const { return m_lastError; }

    // --- Account ---
    Q_INVOKABLE QVariant restoreSession();
    Q_INVOKABLE QVariant login(const QString& identifier, const QString& password);
    Q_INVOKABLE QVariant registerAccount(const QString& name,
                                         const QString& identifier,
                                         const QString& password);
    Q_INVOKABLE void logout();
    Q_INVOKABLE bool updateProfile(const QString& name, const QString& bio);
    Q_INVOKABLE void deleteAccount();

    // --- Messaging ---
    Q_INVOKABLE QVariantList messagesOf(int conversationId);
    Q_INVOKABLE QVariant lastMessage(int conversationId);
    Q_INVOKABLE int send(int conversationId, const QString& text, int replyToId);
    Q_INVOKABLE bool edit(int messageId, const QString& text);
    Q_INVOKABLE bool remove(int messageId);
    Q_INVOKABLE bool react(int messageId, const QString& emoji);
    Q_INVOKABLE void markRead(int conversationId);
    Q_INVOKABLE void setPinned(int conversationId, bool value);
    Q_INVOKABLE void setMuted(int conversationId, bool value);
    Q_INVOKABLE void setArchived(int conversationId, bool value);
    Q_INVOKABLE int createConversation(const QString& title);

    // --- Users ---
    Q_INVOKABLE QVariantList users(const QString& query);
    Q_INVOKABLE QVariant userById(int userId);
    Q_INVOKABLE QString authorName(int userId);
    Q_INVOKABLE QString timeAgo(qint64 timestamp);

    // --- Publications ---
    Q_INVOKABLE QVariantList feed();
    Q_INVOKABLE QVariantList userPosts(int userId);
    Q_INVOKABLE int publish(const QString& caption, const QString& mediaPath);
    Q_INVOKABLE bool editPost(int postId, const QString& caption);
    Q_INVOKABLE bool removePost(int postId);
    Q_INVOKABLE bool toggleLike(int postId);

    // --- Comments ---
    Q_INVOKABLE QVariantList commentsOf(int postId);
    Q_INVOKABLE int commentCount(int postId);
    Q_INVOKABLE int addComment(int postId, const QString& text, int parentId);
    Q_INVOKABLE bool editComment(int commentId, const QString& text);
    Q_INVOKABLE bool removeComment(int commentId);
    Q_INVOKABLE bool toggleCommentLike(int commentId);

signals:
    void userChanged();
    void conversationsChanged();
    void messagesChanged();
    void postsChanged();
    void commentsChanged();
    void lastErrorChanged();

private:
    void notifyAll();
    void setLastError(const QString& message);

    AuthService m_auth;
    QString m_lastError;
};

#endif // NGOMABRIDGE_H
