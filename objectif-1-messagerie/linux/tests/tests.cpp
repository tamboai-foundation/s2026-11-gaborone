// Headless checks for the service layer (no QML, no window).
// Run with: ctest --test-dir build --output-on-failure

#include <cstdio>

#include <QCoreApplication>
#include <QTemporaryDir>
#include <QVariantList>
#include <QVariantMap>
#include <QtGlobal>

#include "NgomaBridge.h"
#include "ReactionService.hpp"
#include "models.h"
#include "services/AuthService.hpp"
#include "services/CommentService.hpp"
#include "services/ConversationService.hpp"
#include "services/MessageService.hpp"
#include "services/PostService.hpp"
#include "services/SeedService.hpp"
#include "services/UserService.hpp"

static int g_failures = 0;

#define CHECK(condition)                                                   \
    do {                                                                   \
        if (!(condition)) {                                                \
            std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__,           \
                         #condition);                                      \
            ++g_failures;                                                  \
        }                                                                  \
    } while (0)

static bool isNullish(const QVariant& value)
{
    return !value.isValid()
        || (value.metaType() == QMetaType::fromType<QObject*>()
            && value.value<QObject*>() == nullptr);
}

static QVariantMap conversationById(const QVariantList& list, int id)
{
    for (const QVariant& item : list) {
        const QVariantMap map = item.toMap();
        if (map.value("id").toInt() == id) {
            return map;
        }
    }
    return {};
}

static QVariantMap conversationByTitle(const QVariantList& list, const QString& title)
{
    for (const QVariant& item : list) {
        const QVariantMap map = item.toMap();
        if (map.value("title").toString() == title) {
            return map;
        }
    }
    return {};
}

static void testSeedGlobal()
{
    CHECK(SeedService::seedGlobal());
    CHECK(User::tms.all().size() == 5);
    CHECK(Post::tms.all().size() == 5);
    CHECK(Comment::tms.all().size() == 3);
}

static void testAuth(AuthService& auth)
{
    QString error;

    CHECK(!auth.registerUser(QStringLiteral(""), QStringLiteral("x@y.z"),
                             QStringLiteral("secret"), &error));
    CHECK(!auth.registerUser(QStringLiteral("Test User"),
                             QStringLiteral("test@example.com"),
                             QStringLiteral("123"), &error));

    CHECK(auth.registerUser(QStringLiteral("Test User"),
                            QStringLiteral("test@example.com"),
                            QStringLiteral("secret123")));
    CHECK(auth.isLoggedIn());
    const int me = auth.currentUserId();
    CHECK(me > 0);

    CHECK(!auth.registerUser(QStringLiteral("Autre"),
                             QStringLiteral("TEST@example.com"),
                             QStringLiteral("secret123")));

    auth.logout();
    CHECK(!auth.isLoggedIn());

    CHECK(!auth.login(QStringLiteral("test@example.com"),
                      QStringLiteral("wrong")));
    CHECK(auth.login(QStringLiteral("test@example.com"),
                     QStringLiteral("secret123")));
    CHECK(auth.currentUserId() == me);

    CHECK(auth.updateProfile(QStringLiteral("Test Renommé"),
                             QStringLiteral("Bio de test")));
    const User user = auth.currentUser();
    CHECK(ngoma::toQString(user.fullName) == QStringLiteral("Test Renommé"));
    CHECK(ngoma::toQString(user.bio) == QStringLiteral("Bio de test"));
}

static void testConversations(int me)
{
    CHECK(SeedService::seedForUser(me));

    QVariantList conversations = ConversationService::listFor(me);
    CHECK(conversations.size() == 4);

    const QVariantMap awa = conversationByTitle(conversations, QStringLiteral("Awa Traoré"));
    const QVariantMap kofi = conversationByTitle(conversations, QStringLiteral("Kofi Mensah"));
    const QVariantMap group = conversationByTitle(conversations, QStringLiteral("Équipe NGoma"));
    const QVariantMap fatou = conversationByTitle(conversations, QStringLiteral("Fatou Diop"));

    CHECK(!awa.isEmpty());
    CHECK(awa.value("unread").toInt() == 2);
    CHECK(awa.value("pinned").toBool());
    CHECK(kofi.value("unread").toInt() == 1);
    CHECK(group.value("unread").toInt() == 0);
    CHECK(fatou.value("muted").toBool());

    const int awaId = awa.value("id").toInt();
    CHECK(ConversationService::create(me, QStringLiteral("Awa Traoré")) == awaId);

    const int moussaId = ConversationService::create(me, QStringLiteral("Moussa Keita"));
    CHECK(moussaId > 0);
    CHECK(ConversationService::create(me, QStringLiteral("Moussa Keita")) == moussaId);
    CHECK(ConversationService::isMember(moussaId, me));

    const int arbitraryId = ConversationService::create(me, QStringLiteral("Projet perso"));
    CHECK(arbitraryId > 0);

    CHECK(ConversationService::markRead(awaId, me));
    conversations = ConversationService::listFor(me);
    CHECK(conversationByTitle(conversations, QStringLiteral("Awa Traoré"))
              .value("unread").toInt() == 0);

    CHECK(ConversationService::setPinned(awaId, me, false));
    CHECK(!ConversationService::memberOf(awaId, me).pinned.is());
    CHECK(ConversationService::setPinned(awaId, me, true));
}

static void testMessages(int me)
{
    const QVariantMap awa = conversationByTitle(
        ConversationService::listFor(me), QStringLiteral("Awa Traoré"));
    const int conversationId = awa.value("id").toInt();

    QVariantList messages = MessageService::mapsFor(conversationId);
    const int initialCount = messages.size();
    CHECK(initialCount == 2);

    const int messageId = MessageService::send(
        conversationId, me, QStringLiteral("  C'est l'équipe  "), 0);
    CHECK(messageId > 0);

    messages = MessageService::mapsFor(conversationId);
    CHECK(messages.size() == initialCount + 1);
    CHECK(messages.last().toMap().value("text").toString()
          == QStringLiteral("C'est l'équipe"));

    CHECK(!MessageService::edit(messageId, me, QStringLiteral("   ")));
    CHECK(MessageService::edit(messageId, me, QStringLiteral("C'est mieux")));
    Message message = Message::tms.get(messageId);
    CHECK(ngoma::toQString(message.text) == QStringLiteral("C'est mieux"));
    CHECK(message.edited.is());

    // Another author cannot edit or delete it.
    const int awaId = UserService::findByEmail(QStringLiteral("awa@ngoma.app")).key().get();
    CHECK(!MessageService::edit(messageId, awaId, QStringLiteral("Pirate")));
    CHECK(!MessageService::remove(messageId, awaId));

    CHECK(MessageService::toggleReaction(messageId, me, QStringLiteral("❤️")));
    CHECK(MessageService::reactionsOf(messageId).value("❤️").toInt() == 1);
    CHECK(!MessageService::toggleReaction(messageId, me, QStringLiteral("❤️")));
    CHECK(MessageService::reactionsOf(messageId).value("❤️").toInt() == 0);

    const QVariant last = MessageService::lastMessage(conversationId);
    CHECK(last.toMap().value("id").toInt() == messageId);

    CHECK(MessageService::remove(messageId, me));
    message = Message::tms.get(messageId);
    CHECK(message.deleted.is());
    CHECK(MessageService::toMap(message).value("text").toString().isEmpty());
    CHECK(MessageService::lastMessage(conversationId).toMap().value("id").toInt()
          != messageId);
}

static void testPosts(int me, int awaId)
{
    CHECK(PostService::userPosts(me).isEmpty());

    const int postId = PostService::publish(me, QStringLiteral("Ma publication"), QString());
    CHECK(postId > 0);
    CHECK(PostService::userPosts(me).size() == 1);
    CHECK(PostService::feed().size() == 6);

    CHECK(!PostService::publish(me, QString(), QString()));

    const int videoId = PostService::publish(me, QStringLiteral("Clip"),
                                             QStringLiteral("/tmp/clip.mp4"));
    CHECK(videoId > 0);
    CHECK(ngoma::toQString(Post::tms.get(videoId).mediaType) == QStringLiteral("video"));

    CHECK(PostService::toggleLike(postId, me));
    CHECK(LikeService::isPostLiked(postId, me));
    CHECK(PostService::toMap(Post::tms.get(postId)).value("likes").toList()
              .contains(me));
    CHECK(!PostService::toggleLike(postId, me));
    CHECK(!LikeService::isPostLiked(postId, me));

    CHECK(!PostService::edit(postId, me, QString()));
    CHECK(PostService::edit(postId, me, QStringLiteral("Publication modifiée")));
    CHECK(PostService::toMap(Post::tms.get(postId)).value("edited").toBool());
    CHECK(!PostService::edit(postId, awaId, QStringLiteral("Pirate")));

    CHECK(!PostService::remove(postId, awaId));
    CHECK(PostService::remove(postId, me));
    CHECK(Post::tms.get(postId).isNull());
}

static void testComments(int me, int awaId)
{
    const int postId = PostService::publish(me, QStringLiteral("Avec commentaires"), QString());
    CHECK(postId > 0);

    CHECK(CommentService::mapsFor(postId).isEmpty());
    CHECK(!CommentService::add(postId, me, QStringLiteral("   "), 0));

    const int firstId = CommentService::add(postId, me, QStringLiteral("Premier"), 0);
    const int replyId = CommentService::add(postId, me, QStringLiteral("Réponse"), firstId);
    CHECK(firstId > 0);
    CHECK(replyId > 0);
    CHECK(CommentService::countFor(postId) == 2);
    CHECK(CommentService::mapsFor(postId).size() == 2);

    const QVariantMap reply = CommentService::toMap(Comment::tms.get(replyId));
    CHECK(reply.value("parentId").toInt() == firstId);

    CHECK(!CommentService::edit(firstId, awaId, QStringLiteral("Pirate")));
    CHECK(!CommentService::edit(firstId, me, QStringLiteral("  ")));
    CHECK(CommentService::edit(firstId, me, QStringLiteral("Premier modifié")));
    CHECK(Comment::tms.get(firstId).edited.is());

    CHECK(CommentService::toggleLike(firstId, me));
    CHECK(CommentService::toMap(Comment::tms.get(firstId))
              .value("likes").toList().contains(me));

    CHECK(CommentService::remove(firstId, me));
    CHECK(Comment::tms.get(firstId).deleted.is());
    CHECK(CommentService::countFor(postId) == 1);

    // Removing the publication also removes its comments and likes.
    CHECK(PostService::remove(postId, me));
    CHECK(Comment::tms.get(firstId).isNull());
    CHECK(Comment::tms.get(replyId).isNull());
    CHECK(!LikeService::isCommentLiked(firstId, me));
}

static void testDeleteAccount(AuthService& auth)
{
    const int me = auth.currentUserId();
    CHECK(me > 0);

    CHECK(auth.deleteAccount());
    CHECK(!auth.isLoggedIn());

    QString error;
    CHECK(!auth.login(QStringLiteral("test@example.com"),
                      QStringLiteral("secret123"), &error));
    CHECK(!error.isEmpty());

    CHECK(!auth.restoreSession());
}

// End-to-end check of the QML contract: the bridge must expose the same
// properties and functions as the former MockBridge.qml.
static void testBridge()
{
    NgomaBridge bridge;
    CHECK(bridge.me() == 0);
    CHECK(isNullish(bridge.user()));

    CHECK(bridge.login(QStringLiteral("awa@ngoma.app"),
                       QStringLiteral("demo1234")).toMap()
              .value("name").toString() == QStringLiteral("Awa Traoré"));
    const int me = bridge.me();
    CHECK(me > 0);

    const QVariantList conversations = bridge.conversations();
    CHECK(!conversations.isEmpty());
    const int conversationId = conversations.first().toMap().value("id").toInt();
    CHECK(conversationId > 0);

    const int messageId = bridge.send(conversationId, QStringLiteral("  Pont  "), 0);
    CHECK(messageId > 0);
    CHECK(bridge.lastMessage(conversationId).toMap().value("id").toInt() == messageId);
    CHECK(bridge.react(messageId, QStringLiteral("👍")));
    CHECK(bridge.edit(messageId, QStringLiteral("Pont modifié")));
    CHECK(bridge.messagesOf(conversationId).last().toMap()
              .value("edited").toBool());
    CHECK(bridge.remove(messageId));
    CHECK(bridge.lastMessage(conversationId).toMap().value("id").toInt() != messageId);

    bridge.markRead(conversationId);
    CHECK(bridge.conversations().first().toMap().value("unread").toInt() == 0);
    bridge.setMuted(conversationId, true);
    bridge.setPinned(conversationId, true);
    bridge.setArchived(conversationId, false);
    const QVariantMap muted = conversationById(bridge.conversations(), conversationId);
    CHECK(muted.value("muted").toBool());
    CHECK(muted.value("pinned").toBool());

    const int postId = bridge.publish(QStringLiteral("Publication du pont"), QString());
    CHECK(postId > 0);
    CHECK(bridge.posts().size() >= 6);
    CHECK(bridge.toggleLike(postId));
    CHECK(PostService::toMap(Post::tms.get(postId)).value("likes")
              .toList().contains(me));
    CHECK(bridge.editPost(postId, QStringLiteral("Publication modifiée")));
    CHECK(bridge.commentCount(postId) == 0);
    const int commentId = bridge.addComment(postId, QStringLiteral("Commentaire"), 0);
    CHECK(commentId > 0);
    CHECK(bridge.commentCount(postId) == 1);
    CHECK(bridge.toggleCommentLike(commentId));
    CHECK(bridge.removeComment(commentId));

    CHECK(bridge.users(QStringLiteral("Awa")).size() >= 1);
    CHECK(bridge.userById(me).toMap().value("name").toString()
          == QStringLiteral("Awa Traoré"));
    CHECK(bridge.authorName(me) == QStringLiteral("Awa Traoré"));
    CHECK(bridge.timeAgo(0).isEmpty());
    CHECK(bridge.timeAgo(QDateTime::currentMSecsSinceEpoch() - 120000)
          == QStringLiteral("il y a 2 min"));

    bridge.logout();
    CHECK(bridge.me() == 0);
    CHECK(isNullish(bridge.user()));

    CHECK(isNullish(bridge.login(QStringLiteral("awa@ngoma.app"),
                                 QStringLiteral("mauvais"))));
    CHECK(!bridge.lastError().isEmpty());

    CHECK(bridge.registerAccount(QStringLiteral("Pont Test"),
                                 QStringLiteral("pont@example.com"),
                                 QStringLiteral("secret123")).toMap()
              .value("name").toString() == QStringLiteral("Pont Test"));
    CHECK(bridge.me() > 0);
    CHECK(bridge.lastError().isEmpty());
}

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("TamboTech"));
    QCoreApplication::setApplicationName(QStringLiteral("NGomaTests"));

    QTemporaryDir temp;
    if (!temp.isValid()) {
        qCritical() << "Cannot create temporary directory";
        return 1;
    }

    qputenv("XDG_CONFIG_HOME", temp.path().toUtf8());
    initTModeler(temp.path() + QStringLiteral("/db"));

    testSeedGlobal();

    AuthService auth;
    testAuth(auth);

    const int me = auth.currentUserId();
    const int awaId = UserService::findByEmail(QStringLiteral("awa@ngoma.app")).key().get();

    testConversations(me);
    testMessages(me);
    testPosts(me, awaId);
    testComments(me, awaId);
    testDeleteAccount(auth);
    testBridge();

    if (g_failures > 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }

    std::fprintf(stderr, "All checks passed\n");
    return 0;
}
