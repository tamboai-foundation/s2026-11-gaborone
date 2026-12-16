#ifndef POSTSERVICE_HPP
#define POSTSERVICE_HPP

#include <algorithm>
#include <vector>

#include <QFileInfo>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include "models.h"
#include "services/LikeService.hpp"
#include "services/TimeUtils.hpp"

// Publications (module 3), shaped for QML:
// { id, authorId, caption, mediaPath, mediaType, time, edited, likes }.
class PostService {
public:
    static QVariantMap toMap(Post post)
    {
        QVariantMap map;
        map["id"] = post.key().get();
        map["authorId"] = ngoma::refOf(post.author);
        map["caption"] = ngoma::toQString(post.caption);
        map["mediaPath"] = ngoma::toQString(post.mediaPath);
        map["mediaType"] = ngoma::toQString(post.mediaType);
        map["time"] = ngoma::toMillis(post.createdAt);
        map["edited"] = ngoma::toBool(post.edited);
        map["likes"] = toVariantList(LikeService::postLikerIds(post.key().get()));
        return map;
    }

    static QVariantList feed()
    {
        std::vector<Post> posts;
        for (auto& post : Post::tms.all()) {
            posts.push_back(post);
        }

        std::sort(posts.begin(), posts.end(),
                  [](const Post& a, const Post& b) {
                      return ngoma::toMillis(a.createdAt) > ngoma::toMillis(b.createdAt);
                  });

        QVariantList list;
        for (auto& post : posts) {
            list.append(toMap(post));
        }
        return list;
    }

    static QVariantList userPosts(int userId)
    {
        Post probe;
        auto posts = Post::tms.with(probe).filter(probe.author == userId);

        std::sort(posts.begin(), posts.end(),
                  [](const Post& a, const Post& b) {
                      return ngoma::toMillis(a.createdAt) > ngoma::toMillis(b.createdAt);
                  });

        QVariantList list;
        for (auto& post : posts) {
            list.append(toMap(post));
        }
        return list;
    }

    static int publish(int authorId, const QString& caption, const QString& mediaPath)
    {
        const QString text = caption.trimmed();
        const QString path = mediaPath.trimmed();
        if (text.isEmpty() && path.isEmpty()) {
            return 0;
        }

        User author = User::tms.get(authorId);
        if (author.isNull()) {
            return 0;
        }

        Post post;
        post.author = author;
        post.caption = ngoma::dbText(text);
        post.mediaPath = ngoma::dbText(path);
        post.mediaType = mediaTypeFor(path).toStdString();
        post.createdAt.set(ngoma::now());
        post.updatedAt.set(ngoma::now());
        post.edited.set(false);

        if (post.save() == 0) {
            return 0;
        }
        return post.key().get();
    }

    static bool edit(int postId, int authorId, const QString& caption)
    {
        Post post = Post::tms.get(postId);
        if (post.isNull() || ngoma::refOf(post.author) != authorId) {
            return false;
        }

        const QString text = caption.trimmed();
        if (text.isEmpty() && ngoma::toQString(post.mediaPath).trimmed().isEmpty()) {
            return false;
        }

        post.caption = ngoma::dbText(text);
        post.updatedAt.set(ngoma::now());
        post.edited.set(true);
        return post.update() > 0;
    }

    // Hard deletion, with explicit cascades (SQL foreign keys are not enforced).
    static bool remove(int postId, int authorId)
    {
        Post post = Post::tms.get(postId);
        if (post.isNull() || ngoma::refOf(post.author) != authorId) {
            return false;
        }

        Comment probe;
        auto comments = Comment::tms.with(probe).filter(probe.post == postId);
        for (auto& comment : comments) {
            LikeService::removeForComment(comment.key().get());
            comment.del();
        }

        LikeService::removeForPost(postId);
        return post.del() > 0;
    }

    static bool toggleLike(int postId, int userId)
    {
        return LikeService::togglePostLike(postId, userId);
    }

    static QString mediaTypeFor(const QString& mediaPath)
    {
        if (mediaPath.trimmed().isEmpty()) {
            return QStringLiteral("none");
        }

        const QString suffix = QFileInfo(mediaPath).suffix().toLower();
        static const QStringList videoSuffixes = {
            "mp4", "mov", "webm", "mkv", "avi", "m4v"
        };
        return videoSuffixes.contains(suffix)
            ? QStringLiteral("video")
            : QStringLiteral("photo");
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

#endif // POSTSERVICE_HPP
