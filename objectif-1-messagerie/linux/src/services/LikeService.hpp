#ifndef LIKESERVICE_HPP
#define LIKESERVICE_HPP

#include <vector>

#include "models.h"
#include "services/TimeUtils.hpp"

// Likes target either a publication or a comment (never both).
// TModeler cannot express that constraint, so it is enforced here: the
// composite uniqueness (user, target) is checked before every insertion.
class LikeService {
public:
    static std::vector<int> postLikerIds(int postId)
    {
        Like probe;
        auto likes = Like::tms.with(probe).filter(probe.post == postId);

        std::vector<int> ids;
        for (auto& like : likes) {
            ids.push_back(ngoma::refOf(like.user));
        }
        return ids;
    }

    static std::vector<int> commentLikerIds(int commentId)
    {
        Like probe;
        auto likes = Like::tms.with(probe).filter(probe.comment == commentId);

        std::vector<int> ids;
        for (auto& like : likes) {
            ids.push_back(ngoma::refOf(like.user));
        }
        return ids;
    }

    static bool isPostLiked(int postId, int userId)
    {
        Like probe;
        auto likes = Like::tms.with(probe).filter(
            (probe.post == postId) && (probe.user == userId));
        return !likes.empty();
    }

    static bool isCommentLiked(int commentId, int userId)
    {
        Like probe;
        auto likes = Like::tms.with(probe).filter(
            (probe.comment == commentId) && (probe.user == userId));
        return !likes.empty();
    }

    // Returns true when the post is liked after the toggle.
    static bool togglePostLike(int postId, int userId)
    {
        Like probe;
        auto likes = Like::tms.with(probe).filter(
            (probe.post == postId) && (probe.user == userId));

        if (!likes.empty()) {
            Like like = likes.first_cp();
            like.del();
            return false;
        }

        User user = User::tms.get(userId);
        Post post = Post::tms.get(postId);
        if (user.isNull() || post.isNull()) {
            return false;
        }

        Like like;
        like.user = user;
        like.post = post;
        like.createdAt.set(ngoma::now());
        like.save();
        return true;
    }

    // Returns true when the comment is liked after the toggle.
    static bool toggleCommentLike(int commentId, int userId)
    {
        Like probe;
        auto likes = Like::tms.with(probe).filter(
            (probe.comment == commentId) && (probe.user == userId));

        if (!likes.empty()) {
            Like like = likes.first_cp();
            like.del();
            return false;
        }

        User user = User::tms.get(userId);
        Comment comment = Comment::tms.get(commentId);
        if (user.isNull() || comment.isNull()) {
            return false;
        }

        Like like;
        like.user = user;
        like.comment = comment;
        like.createdAt.set(ngoma::now());
        like.save();
        return true;
    }

    static void removeForPost(int postId)
    {
        Like probe;
        auto likes = Like::tms.with(probe).filter(probe.post == postId);
        for (auto& like : likes) {
            like.del();
        }
    }

    static void removeForComment(int commentId)
    {
        Like probe;
        auto likes = Like::tms.with(probe).filter(probe.comment == commentId);
        for (auto& like : likes) {
            like.del();
        }
    }
};

#endif // LIKESERVICE_HPP
