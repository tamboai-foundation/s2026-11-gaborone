#ifndef APPSERVICE_H
#define APPSERVICE_H

#include <QObject>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

// ============================================================================
//  AppService : contrôleur entre l'UI (QML) et les modèles TModeler.
//
//  - Il porte TOUTES les règles métier : l'UI reste passive.
//      * seul l'auteur modifie / supprime son message, sa publication, son commentaire ;
//      * on ne lit et n'écrit dans une conversation que si l'on en est membre ;
//      * un seul « j'aime » par (utilisateur, publication) ou (utilisateur, commentaire) ;
//      * une seule réaction par (message, utilisateur, emoji) ;
//      * identifiant (e-mail ou téléphone) unique ; mot de passe jamais stocké en clair.
//  - qml/MockBridge.qml est une fine façade sur ce singleton : mêmes propriétés et
//    fonctions que l'ancien mock, les écrans ne changent pas.
//  - Chaque écriture réussie incrémente `revision` : les liaisons QML qui la lisent
//    se réévaluent, ce qui rafraîchit les écrans.
//  - Une opération refusée renvoie false / 0 / null et renseigne `lastError`.
// ============================================================================
class AppService : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit AppService(QObject *parent = nullptr);

    int revision() const { return m_revision; }
    QString lastError() const { return m_lastError; }

    // ---- Module 1 : utilisateurs ------------------------------------------
    Q_INVOKABLE QVariant restoreSession();
    Q_INVOKABLE QVariant login(const QString &identifier, const QString &password);
    Q_INVOKABLE QVariant registerUser(const QString &name, const QString &identifier, const QString &password);
    Q_INVOKABLE void logout();
    Q_INVOKABLE QVariant currentUser();
    Q_INVOKABLE int meId() const { return m_me; }
    Q_INVOKABLE QVariantList users(const QString &query);
    Q_INVOKABLE QVariant userById(int id);
    Q_INVOKABLE QString authorName(int id);
    Q_INVOKABLE bool updateProfile(const QString &name, const QString &bio);
    Q_INVOKABLE bool deleteAccount();

    // ---- Module 2 : conversations et messages -----------------------------
    Q_INVOKABLE QVariantList conversations();
    Q_INVOKABLE QVariantList messages();
    Q_INVOKABLE QVariantList messagesOf(int conversationId);
    Q_INVOKABLE QVariant lastMessage(int conversationId);
    Q_INVOKABLE int createConversation(const QString &title);
    Q_INVOKABLE int send(int conversationId, const QString &text, int replyToId);
    Q_INVOKABLE bool edit(int messageId, const QString &text);
    Q_INVOKABLE bool remove(int messageId);
    Q_INVOKABLE bool react(int messageId, const QString &emoji);
    Q_INVOKABLE bool markRead(int conversationId);
    Q_INVOKABLE bool setPinned(int conversationId, bool value);
    Q_INVOKABLE bool setMuted(int conversationId, bool value);
    Q_INVOKABLE bool setArchived(int conversationId, bool value);

    // ---- Module 3 : publications et interactions --------------------------
    Q_INVOKABLE QVariantList feed();
    Q_INVOKABLE QVariantList userPosts(int userId);
    Q_INVOKABLE int publish(const QString &caption, const QString &mediaPath);
    Q_INVOKABLE bool editPost(int postId, const QString &caption);
    Q_INVOKABLE bool removePost(int postId);
    Q_INVOKABLE bool toggleLike(int postId);
    Q_INVOKABLE QVariantList commentsOf(int postId);
    Q_INVOKABLE int commentCount(int postId);
    Q_INVOKABLE int addComment(int postId, const QString &text, int parentId);
    Q_INVOKABLE bool editComment(int commentId, const QString &text);
    Q_INVOKABLE bool removeComment(int commentId);
    Q_INVOKABLE bool toggleCommentLike(int commentId);

signals:
    void revisionChanged();
    void lastErrorChanged();

private:
    int m_me = 0;                 // clé de l'utilisateur connecté, 0 si personne
    int m_revision = 0;
    QString m_lastError;

    void changed();               // une écriture a réussi : prévenir l'UI
    void clearError();
    bool failBool(const QString &message);
    int failInt(const QString &message);
    QVariant failVariant(const QString &message);
    bool requireLogin();

    bool removePostInternal(int postId);
    bool removeCommentInternal(int commentId);
    void purgeOrphanConversations();
};

#endif // APPSERVICE_H
