#ifndef VIEWMODELS_H
#define VIEWMODELS_H

#include <QAbstractListModel>
#include "models.h"

#include "TVM.hpp"

// --- Module 1 : Utilisateurs ---
class UserItem : public TItem<User> {
    Q_OBJECT
    TM_QML_ITEM
};

class UserViewModel : public TViewModel<User> {
    Q_OBJECT
    TM_QML_VM(User, UserItem)
};

// --- Module 2 : Messagerie ---
class ConversationItem : public TItem<Conversation> {
    Q_OBJECT
    TM_QML_ITEM
};

class ConversationViewModel : public TViewModel<Conversation> {
    Q_OBJECT
    TM_QML_VM(Conversation, ConversationItem)
};

class ConversationMemberItem : public TItem<ConversationMember> {
    Q_OBJECT
    TM_QML_ITEM
};

class ConversationMemberViewModel : public TViewModel<ConversationMember> {
    Q_OBJECT
    TM_QML_VM(ConversationMember, ConversationMemberItem)
};

class MessageItem : public TItem<Message> {
    Q_OBJECT
    TM_QML_ITEM
};

class MessageViewModel : public TViewModel<Message> {
    Q_OBJECT
    TM_QML_VM(Message, MessageItem)
};

class ReactionItem : public TItem<Reaction> {
    Q_OBJECT
    TM_QML_ITEM
};

class ReactionViewModel : public TViewModel<Reaction> {
    Q_OBJECT
    TM_QML_VM(Reaction, ReactionItem)
};

#endif // VIEWMODELS_H
