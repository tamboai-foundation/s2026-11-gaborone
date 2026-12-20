pragma Singleton
import QtQuick

// toute la logique (règles métier, accès aux modèles) est dans `AppService`
// (src/appservice.cpp). Ici on se contente de relayer, et de rendre les lectures « réactives » :
// chaque lecture dépend de `rev`, qui change après chaque écriture réussie du AppService.
QtObject {
    id: bridge

    readonly property int rev: AppService.revision
    readonly property string lastError: AppService.lastError

    function _orNull(v) { return v === undefined ? null : v }

    // --- Compte ---
    readonly property var user: { rev; return _orNull(AppService.currentUser()) }   // { id, name, bio, joinedAt } ou null
    readonly property int me: { rev; return AppService.meId() }
    function restoreSession() { return _orNull(AppService.restoreSession()) }
    function login(identifier, password) { return _orNull(AppService.login(identifier, password)) }
    function register(name, identifier, password) { return _orNull(AppService.registerUser(name, identifier, password)) }
    function logout() { AppService.logout() }

    // --- Messagerie ---
    readonly property var conversations: { rev; return AppService.conversations() }
    readonly property var messages: { rev; return AppService.messages() }

    function messagesOf(conversationId) { rev; return AppService.messagesOf(conversationId) }
    function lastMessage(conversationId) { rev; return _orNull(AppService.lastMessage(conversationId)) }
    function createConversation(title) { return AppService.createConversation(title) }
    function send(conversationId, text, replyToId) { return AppService.send(conversationId, text, replyToId || 0) }
    function edit(id, text) { return AppService.edit(id, text) }
    function remove(id) { return AppService.remove(id) }
    function react(id, emoji) { return AppService.react(id, emoji) }
    function markRead(id) { return AppService.markRead(id) }
    function setPinned(id, v) { return AppService.setPinned(id, v) }
    function setMuted(id, v) { return AppService.setMuted(id, v) }
    function setArchived(id, v) { return AppService.setArchived(id, v) }

    // --- Gestion des utilisateurs ---
    function users(query) { rev; return AppService.users(query || "") }
    function userById(id) { rev; return _orNull(AppService.userById(id)) }
    function authorName(id) { rev; return AppService.authorName(id) }
    function updateProfile(name, bio) { return AppService.updateProfile(name, bio) }
    function deleteAccount() { return AppService.deleteAccount() }
    function timeAgo(t) {
        var s = Math.max(1, Math.round((Date.now() - t) / 1000))
        if (s < 60) return "à l'instant"
        if (s < 3600) return "il y a " + Math.round(s / 60) + " min"
        if (s < 86400) return "il y a " + Math.round(s / 3600) + " h"
        return "il y a " + Math.round(s / 86400) + " j"
    }

    // --- Publications ---
    readonly property var posts: { rev; return AppService.feed() }

    function feed() { rev; return AppService.feed() }
    function userPosts(userId) { rev; return AppService.userPosts(userId) }
    function publish(caption, mediaPath) { return AppService.publish(caption, mediaPath || "") }
    function editPost(id, caption) { return AppService.editPost(id, caption) }
    function removePost(id) { return AppService.removePost(id) }
    function toggleLike(id) { return AppService.toggleLike(id) }

    function commentsOf(postId) { rev; return AppService.commentsOf(postId) }
    function commentCount(postId) { rev; return AppService.commentCount(postId) }
    function addComment(postId, text, parentId) { return AppService.addComment(postId, text, parentId || 0) }
    function editComment(id, text) { return AppService.editComment(id, text) }
    function removeComment(id) { return AppService.removeComment(id) }
    function toggleCommentLike(id) { return AppService.toggleCommentLike(id) }
}
