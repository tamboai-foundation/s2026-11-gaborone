#ifndef SEEDSERVICE_HPP
#define SEEDSERVICE_HPP

#include <chrono>
#include <vector>

#include <QString>
#include <QStringList>

#include "models.h"
#include "services/ConversationService.hpp"
#include "services/LikeService.hpp"
#include "services/PasswordHasher.hpp"
#include "services/TimeUtils.hpp"
#include "services/UserService.hpp"

// Demo content so the UI is not empty on a fresh database.
// Every demo account uses the password "demo1234".
class SeedService {
public:
    static bool seedGlobal()
    {
        if (!User::tms.all().empty()) {
            return false;
        }

        const int awa = addUser(
            QStringLiteral("Awa Traoré"),
            QStringLiteral("Développeuse mobile, Bamako."),
            QStringLiteral("awa@ngoma.app"), 30);
        const int kofi = addUser(
            QStringLiteral("Kofi Mensah"),
            QStringLiteral("Design et vidéo, Accra."),
            QStringLiteral("kofi@ngoma.app"), 20);
        const int fatou = addUser(
            QStringLiteral("Fatou Diop"),
            QStringLiteral("Étudiante en informatique, Dakar."),
            QStringLiteral("fatou@ngoma.app"), 12);
        const int moussa = addUser(
            QStringLiteral("Moussa Keita"),
            QStringLiteral("Cybersécurité."),
            QStringLiteral("moussa@ngoma.app"), 5);
        const int aicha = addUser(
            QStringLiteral("Aïcha Bello"),
            QStringLiteral("Passionnée de musique et de code."),
            QStringLiteral("aicha@ngoma.app"), 2);

        if (awa <= 0 || kofi <= 0 || fatou <= 0 || moussa <= 0 || aicha <= 0) {
            return false;
        }

        const int post1 = addPost(awa, QStringLiteral("Ma première application de messagerie, étape par étape ✨"), 60);
        const int post2 = addPost(kofi, QStringLiteral("Un petit tour dans les coulisses de notre équipe 🎬"), 120);
        addPost(fatou, QStringLiteral("Astuce du jour : tester chaque écran avant de le montrer."), 330);
        addPost(moussa, QStringLiteral("Pourquoi on chiffre les messages ? Explication en 30 secondes."), 1500);
        addPost(aicha, QStringLiteral("Bienvenue sur NGoma 👋"), 3000);

        LikeService::togglePostLike(post1, kofi);
        LikeService::togglePostLike(post1, fatou);
        LikeService::togglePostLike(post1, moussa);
        LikeService::togglePostLike(post2, awa);

        const int comment1 = addComment(post1, kofi, QStringLiteral("Bravo, très clair !"), 0, 50);
        const int comment2 = addComment(post1, fatou, QStringLiteral("Merci pour le partage 🙏"), 0, 47);
        addComment(post1, awa, QStringLiteral("Merci Kofi !"), comment1, 42);

        if (comment1 > 0) {
            LikeService::toggleCommentLike(comment1, awa);
        }
        if (comment2 > 0) {
            LikeService::toggleCommentLike(comment2, kofi);
        }

        return true;
    }

    // Creates a few conversations for a brand new account (idempotent).
    // Demo users other than the account itself become the contacts.
    static bool seedForUser(int userId)
    {
        User me = User::tms.get(userId);
        if (me.isNull()) {
            return false;
        }

        ConversationMember probe;
        auto mine = ConversationMember::tms.with(probe).filter(probe.user == userId);
        if (!mine.empty()) {
            return false;
        }

        const QStringList demoEmails = {
            QStringLiteral("awa@ngoma.app"),
            QStringLiteral("kofi@ngoma.app"),
            QStringLiteral("fatou@ngoma.app"),
            QStringLiteral("moussa@ngoma.app"),
            QStringLiteral("aicha@ngoma.app"),
        };

        std::vector<User> others;
        for (const QString& email : demoEmails) {
            User user = UserService::findByEmail(email);
            if (UserService::isValid(user) && user.key().get() != userId) {
                others.push_back(user);
            }
        }
        if (others.size() < 3) {
            return false;
        }

        User& first = others[0];
        User& second = others[1];
        User& third = others[2];

        // Direct conversation with the first contact: pinned, two unread messages.
        {
            Conversation conv = addConversation(
                me, UserService::nameOf(first.key().get()), false, ngoma::minutesAgo(120));
            addMember(conv, first, ngoma::now());
            addMessage(conv, first, QStringLiteral("Salut ! Tu as vu le nouveau projet ?"), 65);
            addMessage(conv, first, QStringLiteral("On commence demain matin."), 60);
            touch(conv, 60);

            ConversationMember member = ConversationService::memberOf(conv.key().get(), userId);
            member.pinned.set(true);
            member.update();
        }

        // Group conversation with the whole demo team.
        {
            Conversation conv = addConversation(me, QStringLiteral("Équipe NGoma"), true, ngoma::now());
            for (User& user : others) {
                addMember(conv, user, ngoma::now());
            }
            addMessage(conv, second, QStringLiteral("Bienvenue dans l'équipe NGoma."), 1440);
            addMessage(conv, me, QStringLiteral("Merci, content d'être là !"), 1430);
            touch(conv, 1430);
        }

        // Direct conversation with the second contact, one unread message.
        {
            Conversation conv = addConversation(
                me, UserService::nameOf(second.key().get()), false, ngoma::minutesAgo(180));
            addMember(conv, second, ngoma::now());
            addMessage(conv, second, QStringLiteral("Tu peux m'envoyer le rapport ?"), 150);
            touch(conv, 150);
        }

        // Muted direct conversation with the third contact.
        {
            Conversation conv = addConversation(
                me, UserService::nameOf(third.key().get()), false, ngoma::now());
            addMember(conv, third, ngoma::now());
            addMessage(conv, third, QStringLiteral("Bonne journée à tous."), 2880);
            touch(conv, 2880);

            ConversationMember member = ConversationService::memberOf(conv.key().get(), userId);
            member.muted.set(true);
            member.update();
        }

        return true;
    }

private:
    static int addUser(const QString& name, const QString& bio,
                       const QString& email, int joinedDaysAgo)
    {
        User user;
        user.fullName = ngoma::dbText(name);
        user.bio = ngoma::dbText(bio);
        user.email = ngoma::dbText(email);
        user.phone = "";
        user.passwordHash = ngoma::hashPassword(QStringLiteral("demo1234")).toStdString();
        user.avatarPath = "";
        user.createdAt.set(ngoma::daysAgo(joinedDaysAgo));
        user.updatedAt.set(ngoma::daysAgo(joinedDaysAgo));
        user.isDeleted.set(false);

        if (user.save() == 0) {
            return 0;
        }
        return user.key().get();
    }

    static int addPost(int authorId, const QString& caption, int minutesAgo)
    {
        User author = User::tms.get(authorId);
        if (author.isNull()) {
            return 0;
        }

        Post post;
        post.author = author;
        post.caption = ngoma::dbText(caption);
        post.mediaPath = "";
        post.mediaType = "none";
        post.createdAt.set(ngoma::minutesAgo(minutesAgo));
        post.updatedAt.set(ngoma::minutesAgo(minutesAgo));
        post.edited.set(false);

        if (post.save() == 0) {
            return 0;
        }
        return post.key().get();
    }

    static int addComment(int postId, int authorId, const QString& text,
                          int parentId, int minutesAgo)
    {
        Post post = Post::tms.get(postId);
        User author = User::tms.get(authorId);
        if (post.isNull() || author.isNull()) {
            return 0;
        }

        Comment comment;
        comment.post = post;
        comment.author = author;
        comment.content = ngoma::dbText(text);
        comment.createdAt.set(ngoma::minutesAgo(minutesAgo));
        comment.updatedAt.set(ngoma::minutesAgo(minutesAgo));
        comment.edited.set(false);
        comment.deleted.set(false);

        if (parentId > 0) {
            Comment parent = Comment::tms.get(parentId);
            if (!parent.isNull()) {
                comment.parentComment = parent;
            }
        }

        if (comment.save() == 0) {
            return 0;
        }
        return comment.key().get();
    }

    static Conversation addConversation(User& me, const QString& title,
                                        bool isGroup,
                                        std::chrono::system_clock::time_point lastReadAt)
    {
        Conversation conv;
        conv.title = ngoma::dbText(title);
        conv.isGroup.set(isGroup);
        conv.createdBy = me;
        conv.createdAt.set(ngoma::now());
        conv.updatedAt.set(ngoma::now());
        conv.save();

        addMember(conv, me, lastReadAt);
        return conv;
    }

    static void addMember(Conversation& conv, User& user,
                          std::chrono::system_clock::time_point lastReadAt)
    {
        if (!ConversationService::memberOf(conv.key().get(), user.key().get()).key().empty()) {
            return;
        }

        ConversationMember member;
        member.conversation = conv;
        member.user = user;
        member.lastReadAt.set(lastReadAt);
        member.joinedAt.set(ngoma::now());
        member.pinned.set(false);
        member.muted.set(false);
        member.archived.set(false);
        member.save();
    }

    static void addMessage(Conversation& conv, User& author,
                           const QString& text, int minutesAgo)
    {
        Message message;
        message.conversation = conv;
        message.author = author;
        message.text = ngoma::dbText(text);
        message.time.set(ngoma::minutesAgo(minutesAgo));
        message.edited.set(false);
        message.deleted.set(false);
        message.save();
    }

    static void touch(Conversation& conv, int minutesAgo)
    {
        conv.updatedAt.set(ngoma::minutesAgo(minutesAgo));
        conv.update();
    }
};

#endif // SEEDSERVICE_HPP
