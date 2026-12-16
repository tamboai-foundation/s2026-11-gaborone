#include "NgomaBridge.h"

#include <QDateTime>

#include "services/CommentService.hpp"
#include "services/ConversationService.hpp"
#include "services/MessageService.hpp"
#include "services/PostService.hpp"
#include "services/SeedService.hpp"
#include "services/UserService.hpp"

NgomaBridge::NgomaBridge(QObject* parent)
    : QObject(parent)
{
}

QVariant NgomaBridge::user() const
{
    return m_auth.currentUserVariant();
}

int NgomaBridge::me() const
{
    return m_auth.currentUserId();
}

QVariantList NgomaBridge::conversations()
{
    return ConversationService::listFor(m_auth.currentUserId());
}

QVariantList NgomaBridge::messages()
{
    return MessageService::allMaps();
}

QVariantList NgomaBridge::posts()
{
    return PostService::feed();
}

QVariantList NgomaBridge::comments()
{
    return CommentService::allMaps();
}

// --- Account ---------------------------------------------------------------

QVariant NgomaBridge::restoreSession()
{
    m_auth.restoreSession();
    if (m_auth.isLoggedIn()) {
        SeedService::seedForUser(m_auth.currentUserId());
    }
    notifyAll();
    return user();
}

QVariant NgomaBridge::login(const QString& identifier, const QString& password)
{
    QString error;
    if (!m_auth.login(identifier, password, &error)) {
        setLastError(error);
        notifyAll();
        return QVariant::fromValue<QObject*>(nullptr);
    }

    SeedService::seedForUser(m_auth.currentUserId());
    setLastError(QString());
    notifyAll();
    return user();
}

QVariant NgomaBridge::registerAccount(const QString& name,
                                      const QString& identifier,
                                      const QString& password)
{
    QString error;
    if (!m_auth.registerUser(name, identifier, password, &error)) {
        setLastError(error);
        notifyAll();
        return QVariant::fromValue<QObject*>(nullptr);
    }

    SeedService::seedForUser(m_auth.currentUserId());
    setLastError(QString());
    notifyAll();
    return user();
}

void NgomaBridge::logout()
{
    m_auth.logout();
    setLastError(QString());
    notifyAll();
}

bool NgomaBridge::updateProfile(const QString& name, const QString& bio)
{
    const bool ok = m_auth.updateProfile(name, bio);
    notifyAll();
    return ok;
}

void NgomaBridge::deleteAccount()
{
    m_auth.deleteAccount();
    notifyAll();
}

// --- Messaging -------------------------------------------------------------

QVariantList NgomaBridge::messagesOf(int conversationId)
{
    if (!ConversationService::isMember(conversationId, me())) {
        return {};
    }
    return MessageService::mapsFor(conversationId);
}

QVariant NgomaBridge::lastMessage(int conversationId)
{
    if (!ConversationService::isMember(conversationId, me())) {
        return QVariant::fromValue<QObject*>(nullptr);
    }
    return MessageService::lastMessage(conversationId);
}

int NgomaBridge::send(int conversationId, const QString& text, int replyToId)
{
    if (!ConversationService::isMember(conversationId, me())) {
        return 0;
    }

    const int id = MessageService::send(conversationId, me(), text, replyToId);
    notifyAll();
    return id;
}

bool NgomaBridge::edit(int messageId, const QString& text)
{
    const bool ok = MessageService::edit(messageId, me(), text);
    notifyAll();
    return ok;
}

bool NgomaBridge::remove(int messageId)
{
    const bool ok = MessageService::remove(messageId, me());
    notifyAll();
    return ok;
}

bool NgomaBridge::react(int messageId, const QString& emoji)
{
    const bool ok = MessageService::toggleReaction(messageId, me(), emoji);
    notifyAll();
    return ok;
}

void NgomaBridge::markRead(int conversationId)
{
    ConversationService::markRead(conversationId, me());
    notifyAll();
}

void NgomaBridge::setPinned(int conversationId, bool value)
{
    ConversationService::setPinned(conversationId, me(), value);
    notifyAll();
}

void NgomaBridge::setMuted(int conversationId, bool value)
{
    ConversationService::setMuted(conversationId, me(), value);
    notifyAll();
}

void NgomaBridge::setArchived(int conversationId, bool value)
{
    ConversationService::setArchived(conversationId, me(), value);
    notifyAll();
}

int NgomaBridge::createConversation(const QString& title)
{
    const int id = ConversationService::create(me(), title);
    notifyAll();
    return id;
}

// --- Users -----------------------------------------------------------------

QVariantList NgomaBridge::users(const QString& query)
{
    return UserService::searchMaps(query, me());
}

QVariant NgomaBridge::userById(int userId)
{
    const User user = UserService::findById(userId);
    if (!UserService::isValid(user) || ngoma::toBool(user.isDeleted)) {
        return QVariant::fromValue<QObject*>(nullptr);
    }
    return UserService::toMap(user);
}

QString NgomaBridge::authorName(int userId)
{
    return UserService::nameOf(userId);
}

QString NgomaBridge::timeAgo(qint64 timestamp)
{
    if (timestamp <= 0) {
        return QString();
    }

    const qint64 seconds = qMax<qint64>(
        1, (QDateTime::currentMSecsSinceEpoch() - timestamp) / 1000);

    if (seconds < 60) {
        return QStringLiteral("à l'instant");
    }
    if (seconds < 3600) {
        return QStringLiteral("il y a %1 min").arg(seconds / 60);
    }
    if (seconds < 86400) {
        return QStringLiteral("il y a %1 h").arg(seconds / 3600);
    }
    return QStringLiteral("il y a %1 j").arg(seconds / 86400);
}

// --- Publications ----------------------------------------------------------

QVariantList NgomaBridge::feed()
{
    return PostService::feed();
}

QVariantList NgomaBridge::userPosts(int userId)
{
    return PostService::userPosts(userId);
}

int NgomaBridge::publish(const QString& caption, const QString& mediaPath)
{
    const int id = PostService::publish(me(), caption, mediaPath);
    notifyAll();
    return id;
}

bool NgomaBridge::editPost(int postId, const QString& caption)
{
    const bool ok = PostService::edit(postId, me(), caption);
    notifyAll();
    return ok;
}

bool NgomaBridge::removePost(int postId)
{
    const bool ok = PostService::remove(postId, me());
    notifyAll();
    return ok;
}

bool NgomaBridge::toggleLike(int postId)
{
    const bool ok = PostService::toggleLike(postId, me());
    notifyAll();
    return ok;
}

// --- Comments --------------------------------------------------------------

QVariantList NgomaBridge::commentsOf(int postId)
{
    return CommentService::mapsFor(postId);
}

int NgomaBridge::commentCount(int postId)
{
    return CommentService::countFor(postId);
}

int NgomaBridge::addComment(int postId, const QString& text, int parentId)
{
    const int id = CommentService::add(postId, me(), text, parentId);
    notifyAll();
    return id;
}

bool NgomaBridge::editComment(int commentId, const QString& text)
{
    const bool ok = CommentService::edit(commentId, me(), text);
    notifyAll();
    return ok;
}

bool NgomaBridge::removeComment(int commentId)
{
    const bool ok = CommentService::remove(commentId, me());
    notifyAll();
    return ok;
}

bool NgomaBridge::toggleCommentLike(int commentId)
{
    const bool ok = CommentService::toggleLike(commentId, me());
    notifyAll();
    return ok;
}

// --- Internal --------------------------------------------------------------

void NgomaBridge::notifyAll()
{
    emit userChanged();
    emit conversationsChanged();
    emit messagesChanged();
    emit postsChanged();
    emit commentsChanged();
}

void NgomaBridge::setLastError(const QString& message)
{
    if (m_lastError == message) {
        return;
    }
    m_lastError = message;
    emit lastErrorChanged();
}
