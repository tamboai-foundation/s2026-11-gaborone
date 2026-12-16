#ifndef COMMENTSERVICE_HPP
#define COMMENTSERVICE_HPP

#include <algorithm>
#include <vector>

#include <QVariantList>
#include <QVariantMap>

#include "models.h"
#include "services/LikeService.hpp"
#include "services/TimeUtils.hpp"

// Comments and replies, shaped for QML:
// { id, postId, authorId, text, time, parentId, edited, deleted, likes }.
class CommentService {
public:
    static QVariantMap toMap(Comment comment)
    {
        QVariantMap map;
        map["id"] = comment.key().get();
        map["postId"] = ngoma::refOf(comment.post);
        map["authorId"] = ngoma::refOf(comment.author);
        map["text"] = ngoma::toBool(comment.deleted)
            ? QString()
            : ngoma::toQString(comment.content);
        map["time"] = ngoma::toMillis(comment.createdAt);
        map["parentId"] = comment.parentComment.empty()
            ? 0
            : ngoma::refOf(comment.parentComment);
        map["edited"] = ngoma::toBool(comment.edited);
        map["deleted"] = ngoma::toBool(comment.deleted);
        map["likes"] = toVariantList(
            LikeService::commentLikerIds(comment.key().get()));
        return map;
    }

    static QVariantList allMaps()
    {
        std::vector<Comment> comments;
        for (auto& comment : Comment::tms.all()) {
            comments.push_back(comment);
        }

        std::sort(comments.begin(), comments.end(),
                  [](const Comment& a, const Comment& b) {
                      return ngoma::toMillis(a.createdAt) < ngoma::toMillis(b.createdAt);
                  });

        QVariantList list;
        for (auto& comment : comments) {
            list.append(toMap(comment));
        }
        return list;
    }

    static QVariantList mapsFor(int postId)
    {
        Comment probe;
        auto comments = Comment::tms.with(probe).filter(probe.post == postId);

        std::sort(comments.begin(), comments.end(),
                  [](const Comment& a, const Comment& b) {
                      return ngoma::toMillis(a.createdAt) < ngoma::toMillis(b.createdAt);
                  });

        QVariantList list;
        for (auto& comment : comments) {
            list.append(toMap(comment));
        }
        return list;
    }

    static int countFor(int postId)
    {
        Comment probe;
        auto comments = Comment::tms.with(probe).filter(probe.post == postId);

        int count = 0;
        for (auto& comment : comments) {
            if (!ngoma::toBool(comment.deleted)) {
                count++;
            }
        }
        return count;
    }

    static int add(int postId, int authorId, const QString& text, int parentId)
    {
        const QString body = text.trimmed();
        if (body.isEmpty()) {
            return 0;
        }

        Post post = Post::tms.get(postId);
        User author = User::tms.get(authorId);
        if (post.isNull() || author.isNull()) {
            return 0;
        }

        Comment comment;
        comment.post = post;
        comment.author = author;
        comment.content = ngoma::dbText(body);
        comment.createdAt.set(ngoma::now());
        comment.updatedAt.set(ngoma::now());
        comment.edited.set(false);
        comment.deleted.set(false);

        if (parentId > 0) {
            Comment parent = Comment::tms.get(parentId);
            if (!parent.isNull() && ngoma::refOf(parent.post) == postId) {
                comment.parentComment = parent;
            }
        }

        if (comment.save() == 0) {
            return 0;
        }
        return comment.key().get();
    }

    static bool edit(int commentId, int authorId, const QString& text)
    {
        Comment comment = Comment::tms.get(commentId);
        if (comment.isNull() || ngoma::toBool(comment.deleted)
            || ngoma::refOf(comment.author) != authorId) {
            return false;
        }

        const QString body = text.trimmed();
        if (body.isEmpty()) {
            return false;
        }

        comment.content = ngoma::dbText(body);
        comment.updatedAt.set(ngoma::now());
        comment.edited.set(true);
        return comment.update() > 0;
    }

    // Soft deletion: the text is cleared, the row stays for the thread.
    static bool remove(int commentId, int authorId)
    {
        Comment comment = Comment::tms.get(commentId);
        if (comment.isNull() || ngoma::toBool(comment.deleted)
            || ngoma::refOf(comment.author) != authorId) {
            return false;
        }

        comment.content = " ";
        comment.deleted.set(true);
        comment.updatedAt.set(ngoma::now());
        return comment.update() > 0;
    }

    static bool toggleLike(int commentId, int userId)
    {
        return LikeService::toggleCommentLike(commentId, userId);
    }

private:
    static QVariantList toVariantList(const std::vector<int>& values)
    {
        QVariantList list;
        for (int value : values) {
            list.append(value);
        }
        return list;
    }
};

#endif // COMMENTSERVICE_HPP
