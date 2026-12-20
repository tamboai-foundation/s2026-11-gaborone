#include <QtQml/qqml.h>
#include <QQmlEngine>
#include <QJSEngine>
#include "appservice.h"

#include "models.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <chrono>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace {

constexpr int kMaxMessage = 5000;
constexpr int kMaxCaption = 2200;
constexpr int kMaxComment = 2000;
constexpr int kMaxName = 120;
constexpr int kMaxBio = 500;
constexpr int kMaxConversationTitle = 150;
constexpr int kMinPassword = 6;
constexpr int kMaxPassword = 200;
constexpr int kPbkdf2Iterations = 100000;
constexpr qint64 kMaxMediaBytes = 200LL * 1024 * 1024;

using Clock = std::chrono::system_clock;

// ------------------------------------------------------------------ utilitaires
// TModeler (v1.0.0) relit un texte « qui ressemble à un nombre » (téléphone, « 123 »…) comme
// une valeur vide. On le préfixe donc d'un espace de largeur nulle à l'écriture (str) et on
// le retire à la lecture (tx) : invisible pour l'utilisateur.
const char kMark[] = "\xE2\x80\x8B";
bool looksLikeNumberOrKeyword(const std::string &v)
{
    if (v == "true" || v == "false" || v == "null")
        return true;
    static const QRegularExpression re(QStringLiteral("^[+-]?[0-9.][0-9.eE+-]*$"));
    return re.match(QString::fromStdString(v)).hasMatch();
}
std::string str(const QString &s)
{
    std::string v = s.toStdString();
    // un texte vide n'est pas enregistré par update() : on écrit la marque seule (relue comme "")
    if (v.empty())
        return std::string(kMark);
    if ((looksLikeNumberOrKeyword(v) || v.rfind(kMark, 0) == 0))
        v.insert(0, kMark);
    return v;
}
// Un TextField vide (ou "") est lu comme « sans valeur » par TModeler et get() lève
// std::bad_any_cast : on passe toujours par tx().
template<typename F>
std::string tx(const F &f)
{
    if (f.empty())
        return std::string();
    std::string v = f.get();
    if (v.rfind(kMark, 0) == 0)
        v.erase(0, 3);
    return v;
}

QString qstr(const std::string &s) { return QString::fromStdString(s); }

qint64 toMs(TimeField &t)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(t.time().time_since_epoch()).count();
}

template <class T>
int keyOf(T &x) { return static_cast<int>(x.key().get()); }

// Relation facultative : 0 si elle n'est pas renseignée (lire une relation vide lève une exception).
template <class F>
int refOf(F &field) { return field.empty() ? 0 : field.ref(); }

// Lecture de toute une table. Les volumes de ce module sont faibles ; pour de gros volumes,
// passer par TFlow (listes paginées).
template <class T>
std::vector<T> loadAll()
{
    std::vector<T> out;
    auto list = T::tms.all();
    for (auto &x : list)
        out.push_back(x);
    return out;
}

template <class T>
std::optional<T> byId(int id)
{
    if (id <= 0)
        return std::nullopt;
    T x = T::tms.get(id);
    if (x.isNull())
        return std::nullopt;
    return x;
}

// ------------------------------------------------------------------ identifiants et mots de passe
QString normalizeIdentifier(const QString &raw)
{
    const QString s = raw.trimmed();
    if (s.contains('@'))
        return s.toLower();
    QString phone;
    for (const QChar c : s) {
        if (c.isDigit() || (c == QLatin1Char('+') && phone.isEmpty()))
            phone += c;
    }
    return phone;
}

bool isEmail(const QString &s)
{
    static const QRegularExpression re(QStringLiteral("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$"));
    return re.match(s).hasMatch();
}

bool isPhone(const QString &s)
{
    static const QRegularExpression re(QStringLiteral("^\\+?[0-9]{6,15}$"));
    return re.match(s).hasMatch();
}

QByteArray hmacSha256(const QByteArray &key, const QByteArray &data)
{
    return QMessageAuthenticationCode::hash(data, key, QCryptographicHash::Sha256);
}

// PBKDF2-HMAC-SHA256, un seul bloc de 32 octets.
QByteArray pbkdf2(const QByteArray &password, const QByteArray &salt, int iterations)
{
    QByteArray u = hmacSha256(password, salt + QByteArray("\x00\x00\x00\x01", 4));
    QByteArray t = u;
    for (int i = 1; i < iterations; ++i) {
        u = hmacSha256(password, u);
        for (int j = 0; j < t.size(); ++j)
            t[j] = static_cast<char>(t[j] ^ u[j]);
    }
    return t;
}

// Format stocké : pbkdf2-sha256$itérations$sel(hex)$hash(hex)  (le sel est dans la chaîne)
QString hashPassword(const QString &password)
{
    QByteArray salt(16, 0);
    for (int i = 0; i < salt.size(); ++i)
        salt[i] = static_cast<char>(QRandomGenerator::system()->bounded(256));
    const QByteArray h = pbkdf2(password.toUtf8(), salt, kPbkdf2Iterations);
    return QStringLiteral("pbkdf2-sha256$%1$%2$%3")
        .arg(kPbkdf2Iterations)
        .arg(QString::fromLatin1(salt.toHex()), QString::fromLatin1(h.toHex()));
}

bool verifyPassword(const QString &password, const QString &stored)
{
    const QStringList parts = stored.split('$');
    if (parts.size() != 4 || parts[0] != QLatin1String("pbkdf2-sha256"))
        return false;
    bool ok = false;
    const int iterations = parts[1].toInt(&ok);
    if (!ok || iterations < 1)
        return false;
    const QByteArray salt = QByteArray::fromHex(parts[2].toLatin1());
    const QByteArray expected = QByteArray::fromHex(parts[3].toLatin1());
    const QByteArray actual = pbkdf2(password.toUtf8(), salt, iterations);
    if (actual.size() != expected.size())
        return false;
    int diff = 0; // comparaison en temps constant
    for (int i = 0; i < actual.size(); ++i)
        diff |= static_cast<unsigned char>(actual[i]) ^ static_cast<unsigned char>(expected[i]);
    return diff == 0;
}

// ------------------------------------------------------------------ médias
QString mediaDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/media");
}

const QStringList kPhotoExt = {"jpg", "jpeg", "png", "gif", "webp", "bmp"};
const QStringList kVideoExt = {"mp4", "mov", "mkv", "webm", "avi"};

// Copie le fichier choisi dans le dossier de l'application (le média TModeler garde une référence stable).
bool importMedia(const QString &source, QString &url, QString &type, QString &error)
{
    const QUrl parsed(source);
    QString local;
    if (parsed.isLocalFile())
        local = parsed.toLocalFile();
    else if (parsed.scheme().isEmpty() || parsed.scheme().size() == 1) // chemin simple (ou lettre de lecteur)
        local = source;
    else {
        error = QStringLiteral("Seuls les fichiers locaux sont acceptés.");
        return false;
    }
    const QFileInfo info(local);
    if (!info.exists() || !info.isFile()) {
        error = QStringLiteral("Fichier introuvable.");
        return false;
    }
    if (info.size() > kMaxMediaBytes) {
        error = QStringLiteral("Fichier trop volumineux (200 Mo maximum).");
        return false;
    }
    const QString ext = info.suffix().toLower();
    if (kPhotoExt.contains(ext))
        type = QStringLiteral("photo");
    else if (kVideoExt.contains(ext))
        type = QStringLiteral("video");
    else {
        error = QStringLiteral("Format non pris en charge (photo ou vidéo uniquement).");
        return false;
    }
    QDir().mkpath(mediaDir());
    const QString target = mediaDir() + QLatin1Char('/') + QUuid::createUuid().toString(QUuid::WithoutBraces) + QLatin1Char('.') + ext;
    if (!QFile::copy(local, target)) {
        error = QStringLiteral("Impossible d'enregistrer le fichier.");
        return false;
    }
    url = QUrl::fromLocalFile(target).toString();
    return true;
}

void deleteMediaCopy(const QString &url)
{
    if (url.isEmpty())
        return;
    const QString path = QUrl(url).toLocalFile();
    // on ne supprime que nos propres copies
    if (!path.isEmpty() && QFileInfo(path).absoluteFilePath().startsWith(QDir(mediaDir()).absolutePath() + QLatin1Char('/')))
        QFile::remove(path);
}

// ------------------------------------------------------------------ conversions vers QML
QVariantMap userMap(User &u)
{
    QVariantMap m;
    m["id"] = keyOf(u);
    m["name"] = qstr(tx(u.fullName));
    m["bio"] = qstr(tx(u.bio));
    m["joinedAt"] = toMs(u.createdAt);
    return m;
}

std::optional<ConversationMember> memberOf(int conversationId, int userId)
{
    for (auto &m : loadAll<ConversationMember>()) {
        if (refOf(m.conversation) == conversationId && refOf(m.user) == userId)
            return m;
    }
    return std::nullopt;
}

} // namespace

// ==========================================================================
AppService::AppService(QObject *parent) : QObject(parent) {}

void AppService::changed()
{
    ++m_revision;
    emit revisionChanged();
}

void AppService::clearError()
{
    if (!m_lastError.isEmpty()) {
        m_lastError.clear();
        emit lastErrorChanged();
    }
}

bool AppService::failBool(const QString &message)
{
    m_lastError = message;
    emit lastErrorChanged();
    return false;
}

int AppService::failInt(const QString &message)
{
    failBool(message);
    return 0;
}

QVariant AppService::failVariant(const QString &message)
{
    failBool(message);
    return QVariant();
}

bool AppService::requireLogin()
{
    if (m_me > 0)
        return true;
    return failBool(QStringLiteral("Vous devez être connecté."));
}

// ==========================================================================
//  Module 1 : utilisateurs
// ==========================================================================
QVariant AppService::currentUser()
{
    if (m_me <= 0)
        return QVariant();
    auto u = byId<User>(m_me);
    if (!u || u->isDeleted.is())
        return QVariant();
    return userMap(*u);
}

QVariant AppService::restoreSession()
{
    clearError();
    auto sessions = loadAll<Session>();
    int found = 0;
    for (auto it = sessions.rbegin(); it != sessions.rend(); ++it) {
        const int uid = refOf(it->user);
        auto u = byId<User>(uid);
        if (u && !u->isDeleted.is()) {
            found = uid;
            break;
        }
    }
    if (!found) {
        for (auto &s : sessions)
            s.del(); // sessions périmées
    }
    if (m_me != found) {
        m_me = found;
        changed();
    }
    return found ? currentUser() : QVariant();
}

QVariant AppService::login(const QString &identifier, const QString &password)
{
    clearError();
    const QString id = normalizeIdentifier(identifier);
    if (id.isEmpty() || password.isEmpty())
        return failVariant(QStringLiteral("Identifiant et mot de passe requis."));

    std::optional<User> candidate;
    for (auto &u : loadAll<User>()) {
        if (u.isDeleted.is())
            continue;
        if (qstr(tx(u.email)) == id || qstr(tx(u.phone)) == id) {
            candidate = u;
            break;
        }
    }
    // même coût de calcul que le compte existe ou non (pas d'indice sur l'existence du compte)
    const bool ok = candidate ? verifyPassword(password, qstr(tx(candidate->passwordHash)))
                              : (verifyPassword(password, QStringLiteral("pbkdf2-sha256$1$00$00")), false);
    if (!ok)
        return failVariant(QStringLiteral("Identifiant ou mot de passe incorrect."));

    for (auto &s : loadAll<Session>())
        s.del();
    Session session;
    session.user = *candidate;
    session.createdAt = Clock::now();
    if (session.save() <= 0)
        return failVariant(QStringLiteral("Connexion impossible (session non enregistrée)."));
    m_me = keyOf(*candidate);
    changed();
    return currentUser();
}

QVariant AppService::registerUser(const QString &name, const QString &identifier, const QString &password)
{
    clearError();
    const QString fullName = name.trimmed();
    const QString id = normalizeIdentifier(identifier);

    if (fullName.isEmpty())
        return failVariant(QStringLiteral("Le nom est obligatoire."));
    if (fullName.size() > kMaxName)
        return failVariant(QStringLiteral("Nom trop long (%1 caractères maximum).").arg(kMaxName));
    const bool asEmail = isEmail(id);
    if (!asEmail && !isPhone(id))
        return failVariant(QStringLiteral("Saisissez une adresse e-mail ou un numéro de téléphone valide."));
    if (password.size() < kMinPassword)
        return failVariant(QStringLiteral("Mot de passe trop court (%1 caractères minimum).").arg(kMinPassword));
    if (password.size() > kMaxPassword)
        return failVariant(QStringLiteral("Mot de passe trop long."));

    for (auto &u : loadAll<User>()) {
        if (u.isDeleted.is())
            continue;
        if (qstr(tx(u.email)) == id || qstr(tx(u.phone)) == id)
            return failVariant(QStringLiteral("Un compte existe déjà avec cet identifiant."));
    }

    User user;
    user.fullName = str(fullName);
    user.bio = std::string();
    user.email = asEmail ? str(id) : std::string();
    user.phone = asEmail ? std::string() : str(id);
    user.passwordHash = str(hashPassword(password));
    user.avatarPath = std::string();
    user.createdAt = Clock::now();
    user.updatedAt = Clock::now();
    user.isDeleted = false;
    if (user.save() <= 0)
        return failVariant(QStringLiteral("Inscription impossible."));
    ensureUserIndexes(); // filet de sécurité côté base (la table existe maintenant)

    for (auto &s : loadAll<Session>())
        s.del();
    Session session;
    session.user = user;
    session.createdAt = Clock::now();
    session.save();
    m_me = keyOf(user);
    changed();
    return currentUser();
}

void AppService::logout()
{
    for (auto &s : loadAll<Session>())
        s.del();
    m_me = 0;
    clearError();
    changed();
}

QVariantList AppService::users(const QString &query)
{
    QVariantList out;
    if (m_me <= 0)
        return out;
    const QString q = query.trimmed().toLower();
    QVariantList others;
    for (auto &u : loadAll<User>()) {
        if (u.isDeleted.is())
            continue;
        if (!q.isEmpty() && !qstr(tx(u.fullName)).toLower().contains(q) && !qstr(tx(u.bio)).toLower().contains(q))
            continue;
        if (keyOf(u) == m_me)
            out.prepend(userMap(u)); // moi en premier
        else
            others.append(userMap(u));
    }
    out.append(others);
    return out;
}

QVariant AppService::userById(int id)
{
    auto u = byId<User>(id);
    if (!u || u->isDeleted.is())
        return QVariant();
    return userMap(*u);
}

QString AppService::authorName(int id)
{
    auto u = byId<User>(id);
    if (!u || u->isDeleted.is())
        return QStringLiteral("Utilisateur");
    return qstr(tx(u->fullName));
}

bool AppService::updateProfile(const QString &name, const QString &bio)
{
    clearError();
    if (!requireLogin())
        return false;
    const QString n = name.trimmed();
    const QString b = bio.trimmed();
    if (n.isEmpty())
        return failBool(QStringLiteral("Le nom est obligatoire."));
    if (n.size() > kMaxName)
        return failBool(QStringLiteral("Nom trop long (%1 caractères maximum).").arg(kMaxName));
    if (b.size() > kMaxBio)
        return failBool(QStringLiteral("Description trop longue (%1 caractères maximum).").arg(kMaxBio));
    auto u = byId<User>(m_me);
    if (!u)
        return failBool(QStringLiteral("Compte introuvable."));
    u->fullName = str(n);
    u->bio = str(b);
    u->updatedAt = Clock::now();
    if (u->update() <= 0)
        return failBool(QStringLiteral("Enregistrement impossible."));
    changed();
    return true;
}

bool AppService::deleteAccount()
{
    clearError();
    if (!requireLogin())
        return false;
    auto me = byId<User>(m_me);
    if (!me)
        return failBool(QStringLiteral("Compte introuvable."));
    const int uid = m_me;

    // 1) mes publications (avec leurs commentaires et j'aime)
    for (auto &p : loadAll<Post>())
        if (refOf(p.author) == uid)
            removePostInternal(keyOf(p));
    // 2) mes commentaires sur les publications des autres
    for (auto &c : loadAll<Comment>())
        if (refOf(c.author) == uid && !c.deleted.is())
            removeCommentInternal(keyOf(c));
    // 3) mes j'aime et mes réactions
    for (auto &l : loadAll<Like>())
        if (refOf(l.user) == uid)
            l.del();
    for (auto &r : loadAll<Reaction>())
        if (refOf(r.user) == uid)
            r.del();
    // 4) mes messages sont effacés (le texte disparaît), mes appartenances aux conversations aussi
    for (auto &m : loadAll<Message>()) {
        if (refOf(m.author) == uid && !m.deleted.is()) {
            m.text = std::string(kMark);
            m.deleted = true;
            m.update();
        }
    }
    for (auto &cm : loadAll<ConversationMember>())
        if (refOf(cm.user) == uid)
            cm.del();
    purgeOrphanConversations();
    // 5) sessions, puis anonymisation du compte (suppression douce : l'intégrité des liens est conservée)
    for (auto &s : loadAll<Session>())
        s.del();
    me->fullName = std::string("Utilisateur supprimé");
    me->bio = std::string(kMark);
    // l'identifiant est libéré (réinscription possible) ; valeurs uniques pour ne pas heurter les index
    me->email = std::string("supprime-") + std::to_string(uid) + "@invalide.local";
    me->phone = std::string("supprime-") + std::to_string(uid);
    me->passwordHash = std::string("supprime");
    me->avatarPath = std::string(kMark);
    me->isDeleted = true;
    me->deletedAt = Clock::now();
    me->updatedAt = Clock::now();
    if (me->update() <= 0)
        return failBool(QStringLiteral("Suppression du compte impossible."));
    m_me = 0;
    changed();
    return true;
}

void AppService::purgeOrphanConversations()
{
    std::set<int> withMembers;
    for (auto &cm : loadAll<ConversationMember>())
        withMembers.insert(refOf(cm.conversation));
    for (auto &c : loadAll<Conversation>()) {
        const int cid = keyOf(c);
        if (withMembers.count(cid))
            continue;
        std::set<int> messageIds;
        for (auto &m : loadAll<Message>())
            if (refOf(m.conversation) == cid)
                messageIds.insert(keyOf(m));
        for (auto &r : loadAll<Reaction>())
            if (messageIds.count(refOf(r.message)))
                r.del();
        for (auto &m : loadAll<Message>())
            if (refOf(m.conversation) == cid)
                m.del();
        c.del();
    }
}

// ==========================================================================
//  Module 2 : conversations et messages
// ==========================================================================
QVariantList AppService::conversations()
{
    QVariantList out;
    if (m_me <= 0)
        return out;

    std::map<int, ConversationMember> mine;                // conversation -> mon appartenance
    std::map<int, std::vector<int>> membersByConversation; // conversation -> utilisateurs
    for (auto &cm : loadAll<ConversationMember>()) {
        const int cid = refOf(cm.conversation);
        const int uid = refOf(cm.user);
        membersByConversation[cid].push_back(uid);
        if (uid == m_me)
            mine.insert_or_assign(cid, cm);
    }
    if (mine.empty())
        return out;

    std::map<int, QString> names;
    for (auto &u : loadAll<User>())
        names[keyOf(u)] = u.isDeleted.is() ? QStringLiteral("Utilisateur") : qstr(tx(u.fullName));

    std::map<int, int> unread;
    for (auto &m : loadAll<Message>()) {
        const int cid = refOf(m.conversation);
        auto it = mine.find(cid);
        if (it == mine.end() || m.deleted.is() || refOf(m.author) == m_me)
            continue;
        if (m.time.time() > it->second.lastReadAt.time())
            unread[cid]++;
    }

    struct Row { qint64 updated; int id; QVariantMap map; };
    std::vector<Row> rows;
    for (auto &c : loadAll<Conversation>()) {
        const int cid = keyOf(c);
        auto it = mine.find(cid);
        if (it == mine.end())
            continue;
        QString title = qstr(tx(c.title));
        const auto &members = membersByConversation[cid];
        if (!c.isGroup.is() && members.size() == 2) {
            const int other = members[0] == m_me ? members[1] : members[0];
            title = names.count(other) ? names[other] : QStringLiteral("Utilisateur");
        } else if (title.isEmpty()) {
            title = QStringLiteral("Conversation");
        }
        QVariantMap m;
        m["id"] = cid;
        m["title"] = title;
        m["unread"] = unread.count(cid) ? unread[cid] : 0;
        m["pinned"] = it->second.pinned.is();
        m["muted"] = it->second.muted.is();
        m["archived"] = it->second.archived.is();
        m["isGroup"] = c.isGroup.is();
        rows.push_back({toMs(c.updatedAt), cid, m});
    }
    std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
        return a.updated != b.updated ? a.updated > b.updated : a.id > b.id;
    });
    for (auto &r : rows)
        out.append(r.map);
    return out;
}

namespace {
QVariantMap messageMap(Message &m, const std::map<int, std::map<QString, int>> &reactions)
{
    QVariantMap out;
    const int id = keyOf(m);
    out["id"] = id;
    out["conversationId"] = refOf(m.conversation);
    out["authorId"] = refOf(m.author);
    out["text"] = m.deleted.is() ? QString() : qstr(tx(m.text));
    out["time"] = toMs(m.time);
    out["replyToId"] = refOf(m.replyTo);
    out["edited"] = m.edited.is();
    out["deleted"] = m.deleted.is();
    QVariantMap r;
    auto it = reactions.find(id);
    if (it != reactions.end())
        for (const auto &kv : it->second)
            r[kv.first] = kv.second;
    out["reactions"] = r;
    return out;
}

std::map<int, std::map<QString, int>> reactionCounts()
{
    std::map<int, std::map<QString, int>> counts;
    for (auto &r : loadAll<Reaction>())
        counts[refOf(r.message)][qstr(tx(r.emoji))]++;
    return counts;
}
} // namespace

QVariantList AppService::messages()
{
    QVariantList out;
    if (m_me <= 0)
        return out;
    std::set<int> myConversations;
    for (auto &cm : loadAll<ConversationMember>())
        if (refOf(cm.user) == m_me)
            myConversations.insert(refOf(cm.conversation));
    if (myConversations.empty())
        return out;
    const auto reactions = reactionCounts();
    auto all = loadAll<Message>();
    std::sort(all.begin(), all.end(), [](Message &a, Message &b) { return keyOf(a) < keyOf(b); });
    for (auto &m : all)
        if (myConversations.count(refOf(m.conversation)))
            out.append(messageMap(m, reactions));
    return out;
}

QVariantList AppService::messagesOf(int conversationId)
{
    QVariantList out;
    if (m_me <= 0 || !memberOf(conversationId, m_me))
        return out;
    for (const auto &v : messages()) {
        const QVariantMap m = v.toMap();
        if (m["conversationId"].toInt() == conversationId)
            out.append(m);
    }
    return out;
}

QVariant AppService::lastMessage(int conversationId)
{
    const QVariantList list = messagesOf(conversationId);
    for (int i = list.size() - 1; i >= 0; --i)
        if (!list[i].toMap()["deleted"].toBool())
            return list[i];
    return QVariant();
}

int AppService::createConversation(const QString &title)
{
    clearError();
    if (!requireLogin())
        return 0;
    const QString t = title.trimmed();
    if (t.isEmpty())
        return failInt(QStringLiteral("Le nom est obligatoire."));
    if (t.size() > kMaxConversationTitle)
        return failInt(QStringLiteral("Nom trop long (%1 caractères maximum).").arg(kMaxConversationTitle));

    auto me = byId<User>(m_me);
    if (!me)
        return failInt(QStringLiteral("Compte introuvable."));

    // Le titre peut être le nom d'une personne : on ouvre (ou crée) la conversation à deux avec elle.
    std::optional<User> other;
    for (auto &u : loadAll<User>()) {
        if (!u.isDeleted.is() && keyOf(u) != m_me && qstr(tx(u.fullName)).compare(t, Qt::CaseInsensitive) == 0) {
            other = u;
            break;
        }
    }

    std::map<int, std::set<int>> membersByConversation;
    std::set<int> mine;
    for (auto &cm : loadAll<ConversationMember>()) {
        membersByConversation[refOf(cm.conversation)].insert(refOf(cm.user));
        if (refOf(cm.user) == m_me)
            mine.insert(refOf(cm.conversation));
    }

    if (other) {
        const int otherId = keyOf(*other);
        for (auto &c : loadAll<Conversation>()) {
            const int cid = keyOf(c);
            if (c.isGroup.is() || !mine.count(cid))
                continue;
            const auto &members = membersByConversation[cid];
            if (members.size() == 2 && members.count(otherId)) {
                auto cm = memberOf(cid, m_me);
                if (cm && cm->archived.is()) { // une conversation archivée redevient visible
                    cm->archived = false;
                    cm->update();
                    changed();
                }
                return cid;
            }
        }
    }

    Conversation conv;
    conv.title = other ? std::string() : str(t); // conversation à deux : titre dérivé du correspondant
    conv.isGroup = !other;
    conv.createdBy = *me;
    conv.createdAt = Clock::now();
    conv.updatedAt = Clock::now();
    if (conv.save() <= 0)
        return failInt(QStringLiteral("Création de la conversation impossible."));

    auto addMember = [&](User &u) {
        ConversationMember cm;
        cm.conversation = conv;
        cm.user = u;
        cm.lastReadAt = Clock::now();
        cm.joinedAt = Clock::now();
        cm.pinned = false;
        cm.muted = false;
        cm.archived = false;
        return cm.save() > 0;
    };
    bool ok = addMember(*me);
    if (ok && other)
        ok = addMember(*other);
    if (!ok) {
        // annuler ce qui a été créé
        for (auto &cm : loadAll<ConversationMember>())
            if (refOf(cm.conversation) == keyOf(conv))
                cm.del();
        conv.del();
        return failInt(QStringLiteral("Création de la conversation impossible."));
    }
    changed();
    return keyOf(conv);
}

int AppService::send(int conversationId, const QString &text, int replyToId)
{
    clearError();
    if (!requireLogin())
        return 0;
    const QString t = text.trimmed();
    if (t.isEmpty())
        return failInt(QStringLiteral("Le message est vide."));
    if (t.size() > kMaxMessage)
        return failInt(QStringLiteral("Message trop long (%1 caractères maximum).").arg(kMaxMessage));
    auto member = memberOf(conversationId, m_me);
    if (!member)
        return failInt(QStringLiteral("Vous ne faites pas partie de cette conversation."));
    auto conv = byId<Conversation>(conversationId);
    auto me = byId<User>(m_me);
    if (!conv || !me)
        return failInt(QStringLiteral("Conversation introuvable."));

    std::optional<Message> quoted;
    if (replyToId > 0) {
        quoted = byId<Message>(replyToId);
        if (!quoted || refOf(quoted->conversation) != conversationId)
            return failInt(QStringLiteral("Le message cité n'appartient pas à cette conversation."));
    }

    Message m;
    m.conversation = *conv;
    m.author = *me;
    if (quoted)
        m.replyTo = *quoted;
    m.text = str(t);
    m.time = Clock::now();
    m.edited = false;
    m.deleted = false;
    if (m.save() <= 0)
        return failInt(QStringLiteral("Envoi impossible."));

    conv->updatedAt = Clock::now();
    conv->update();
    member->lastReadAt = Clock::now(); // écrire dans une conversation la marque comme lue
    member->update();
    changed();
    return keyOf(m);
}

bool AppService::edit(int messageId, const QString &text)
{
    clearError();
    if (!requireLogin())
        return false;
    auto m = byId<Message>(messageId);
    if (!m)
        return failBool(QStringLiteral("Message introuvable."));
    if (refOf(m->author) != m_me)
        return failBool(QStringLiteral("Seul l'auteur peut modifier son message."));
    if (m->deleted.is())
        return failBool(QStringLiteral("Ce message a été supprimé."));
    if (!memberOf(refOf(m->conversation), m_me))
        return failBool(QStringLiteral("Vous ne faites plus partie de cette conversation."));
    const QString t = text.trimmed();
    if (t.isEmpty())
        return failBool(QStringLiteral("Le message est vide."));
    if (t.size() > kMaxMessage)
        return failBool(QStringLiteral("Message trop long (%1 caractères maximum).").arg(kMaxMessage));
    m->text = str(t);
    m->edited = true;
    if (m->update() <= 0)
        return failBool(QStringLiteral("Modification impossible."));
    changed();
    return true;
}

bool AppService::remove(int messageId)
{
    clearError();
    if (!requireLogin())
        return false;
    auto m = byId<Message>(messageId);
    if (!m)
        return failBool(QStringLiteral("Message introuvable."));
    if (refOf(m->author) != m_me)
        return failBool(QStringLiteral("Seul l'auteur peut supprimer son message."));
    if (m->deleted.is())
        return true;
    // suppression douce : les messages qui le citent restent valides
    m->text = std::string(kMark);
    m->deleted = true;
    if (m->update() <= 0)
        return failBool(QStringLiteral("Suppression impossible."));
    for (auto &r : loadAll<Reaction>())
        if (refOf(r.message) == messageId)
            r.del();
    changed();
    return true;
}

bool AppService::react(int messageId, const QString &emoji)
{
    clearError();
    if (!requireLogin())
        return false;
    const QString e = emoji.trimmed();
    if (e.isEmpty() || e.size() > 32)
        return failBool(QStringLiteral("Emoji invalide."));
    auto m = byId<Message>(messageId);
    if (!m)
        return failBool(QStringLiteral("Message introuvable."));
    if (m->deleted.is())
        return failBool(QStringLiteral("Impossible de réagir à un message supprimé."));
    if (!memberOf(refOf(m->conversation), m_me))
        return failBool(QStringLiteral("Vous ne faites pas partie de cette conversation."));
    auto me = byId<User>(m_me);
    if (!me)
        return failBool(QStringLiteral("Compte introuvable."));

    // unicité (message, utilisateur, emoji) : même réaction = on la retire (bascule)
    for (auto &r : loadAll<Reaction>()) {
        if (refOf(r.message) == messageId && refOf(r.user) == m_me && qstr(tx(r.emoji)) == e) {
            if (r.del() <= 0)
                return failBool(QStringLiteral("Réaction impossible."));
            changed();
            return true;
        }
    }
    Reaction r;
    r.message = *m;
    r.user = *me;
    r.emoji = str(e);
    r.createdAt = Clock::now();
    if (r.save() <= 0)
        return failBool(QStringLiteral("Réaction impossible."));
    changed();
    return true;
}

bool AppService::markRead(int conversationId)
{
    clearError();
    if (!requireLogin())
        return false;
    auto cm = memberOf(conversationId, m_me);
    if (!cm)
        return failBool(QStringLiteral("Vous ne faites pas partie de cette conversation."));
    cm->lastReadAt = Clock::now();
    if (cm->update() <= 0)
        return failBool(QStringLiteral("Enregistrement impossible."));
    changed();
    return true;
}

namespace {
template <class Setter>
bool updateMine(AppService *self, int conversationId, int me, Setter set, QString &error)
{
    Q_UNUSED(self)
    auto cm = memberOf(conversationId, me);
    if (!cm) {
        error = QStringLiteral("Vous ne faites pas partie de cette conversation.");
        return false;
    }
    set(*cm);
    if (cm->update() <= 0) {
        error = QStringLiteral("Enregistrement impossible.");
        return false;
    }
    return true;
}
} // namespace

bool AppService::setPinned(int conversationId, bool value)
{
    clearError();
    if (!requireLogin())
        return false;
    QString err;
    if (!updateMine(this, conversationId, m_me, [&](ConversationMember &cm) { cm.pinned = value; }, err))
        return failBool(err);
    changed();
    return true;
}

bool AppService::setMuted(int conversationId, bool value)
{
    clearError();
    if (!requireLogin())
        return false;
    QString err;
    if (!updateMine(this, conversationId, m_me, [&](ConversationMember &cm) { cm.muted = value; }, err))
        return failBool(err);
    changed();
    return true;
}

bool AppService::setArchived(int conversationId, bool value)
{
    clearError();
    if (!requireLogin())
        return false;
    QString err;
    if (!updateMine(this, conversationId, m_me, [&](ConversationMember &cm) { cm.archived = value; }, err))
        return failBool(err);
    changed();
    return true;
}

// ==========================================================================
//  Module 3 : publications et interactions
// ==========================================================================
namespace {
// Posts et commentaires : j'aime groupés par cible.
struct LikeIndex {
    std::map<int, QVariantList> byPost;
    std::map<int, QVariantList> byComment;
};

LikeIndex likeIndex()
{
    LikeIndex idx;
    for (auto &l : loadAll<Like>()) {
        const int post = refOf(l.post);
        const int comment = refOf(l.comment);
        const int user = refOf(l.user);
        if (comment > 0)
            idx.byComment[comment].append(user);
        else if (post > 0)
            idx.byPost[post].append(user);
    }
    return idx;
}

QVariantMap postMap(Post &p, LikeIndex &likes)
{
    QVariantMap m;
    const int id = keyOf(p);
    m["id"] = id;
    m["authorId"] = refOf(p.author);
    m["caption"] = qstr(tx(p.caption));
    m["mediaPath"] = qstr(tx(p.mediaPath));
    m["mediaType"] = qstr(tx(p.mediaType));
    m["time"] = toMs(p.createdAt);
    m["edited"] = p.edited.is();
    m["likes"] = likes.byPost.count(id) ? likes.byPost[id] : QVariantList();
    return m;
}

QVariantList postsWhere(std::function<bool(Post &)> keep)
{
    auto posts = loadAll<Post>();
    std::sort(posts.begin(), posts.end(), [](Post &a, Post &b) {
        const qint64 ta = toMs(a.createdAt), tb = toMs(b.createdAt);
        return ta != tb ? ta > tb : keyOf(a) > keyOf(b);
    });
    LikeIndex likes = likeIndex();
    QVariantList out;
    for (auto &p : posts)
        if (keep(p))
            out.append(postMap(p, likes));
    return out;
}
} // namespace

QVariantList AppService::feed()
{
    if (m_me <= 0)
        return {};
    return postsWhere([](Post &) { return true; });
}

QVariantList AppService::userPosts(int userId)
{
    if (m_me <= 0)
        return {};
    return postsWhere([&](Post &p) { return refOf(p.author) == userId; });
}

int AppService::publish(const QString &caption, const QString &mediaPath)
{
    clearError();
    if (!requireLogin())
        return 0;
    const QString c = caption.trimmed();
    const QString source = mediaPath.trimmed();
    if (c.isEmpty() && source.isEmpty())
        return failInt(QStringLiteral("Ajoutez une légende ou un média."));
    if (c.size() > kMaxCaption)
        return failInt(QStringLiteral("Légende trop longue (%1 caractères maximum).").arg(kMaxCaption));
    auto me = byId<User>(m_me);
    if (!me)
        return failInt(QStringLiteral("Compte introuvable."));

    QString url, type = QStringLiteral("none"), error;
    if (!source.isEmpty() && !importMedia(source, url, type, error))
        return failInt(error);

    Post p;
    p.author = *me;
    p.caption = str(c);
    p.mediaType = str(type);
    p.mediaPath = str(url);
    p.createdAt = Clock::now();
    p.updatedAt = Clock::now();
    p.edited = false;
    if (p.save() <= 0) {
        deleteMediaCopy(url);
        return failInt(QStringLiteral("Publication impossible."));
    }
    changed();
    return keyOf(p);
}

bool AppService::editPost(int postId, const QString &caption)
{
    clearError();
    if (!requireLogin())
        return false;
    auto p = byId<Post>(postId);
    if (!p)
        return failBool(QStringLiteral("Publication introuvable."));
    if (refOf(p->author) != m_me)
        return failBool(QStringLiteral("Seul l'auteur peut modifier sa publication."));
    const QString c = caption.trimmed();
    if (c.isEmpty() && tx(p->mediaPath).empty())
        return failBool(QStringLiteral("La légende ne peut pas être vide sans média."));
    if (c.size() > kMaxCaption)
        return failBool(QStringLiteral("Légende trop longue (%1 caractères maximum).").arg(kMaxCaption));
    p->caption = str(c);
    p->updatedAt = Clock::now();
    p->edited = true;
    if (p->update() <= 0)
        return failBool(QStringLiteral("Modification impossible."));
    changed();
    return true;
}

bool AppService::removePostInternal(int postId)
{
    auto p = byId<Post>(postId);
    if (!p)
        return false;
    std::set<int> commentIds;
    for (auto &c : loadAll<Comment>())
        if (refOf(c.post) == postId)
            commentIds.insert(keyOf(c));
    for (auto &l : loadAll<Like>()) {
        if (refOf(l.post) == postId || commentIds.count(refOf(l.comment)))
            l.del();
    }
    // réponses d'abord, puis commentaires racines (l'ordre évite de casser la relation parent)
    for (int pass = 0; pass < 2; ++pass) {
        for (auto &c : loadAll<Comment>()) {
            if (refOf(c.post) != postId)
                continue;
            const bool isReply = refOf(c.parentComment) > 0;
            if ((pass == 0) == isReply)
                c.del();
        }
    }
    const QString media = qstr(tx(p->mediaPath));
    if (p->del() <= 0)
        return false;
    deleteMediaCopy(media);
    return true;
}

bool AppService::removePost(int postId)
{
    clearError();
    if (!requireLogin())
        return false;
    auto p = byId<Post>(postId);
    if (!p)
        return failBool(QStringLiteral("Publication introuvable."));
    if (refOf(p->author) != m_me)
        return failBool(QStringLiteral("Seul l'auteur peut supprimer sa publication."));
    if (!removePostInternal(postId))
        return failBool(QStringLiteral("Suppression impossible."));
    changed();
    return true;
}

bool AppService::toggleLike(int postId)
{
    clearError();
    if (!requireLogin())
        return false;
    auto p = byId<Post>(postId);
    if (!p)
        return failBool(QStringLiteral("Publication introuvable."));
    auto me = byId<User>(m_me);
    if (!me)
        return failBool(QStringLiteral("Compte introuvable."));
    // un seul « j'aime » par (utilisateur, publication) : même geste = on le retire
    for (auto &l : loadAll<Like>()) {
        if (refOf(l.user) == m_me && refOf(l.post) == postId && refOf(l.comment) == 0) {
            if (l.del() <= 0)
                return failBool(QStringLiteral("Action impossible."));
            changed();
            return true;
        }
    }
    Like l;
    l.user = *me;
    l.post = *p;
    l.createdAt = Clock::now();
    if (l.save() <= 0)
        return failBool(QStringLiteral("Action impossible."));
    changed();
    return true;
}

QVariantList AppService::commentsOf(int postId)
{
    QVariantList out;
    if (m_me <= 0)
        return out;
    auto comments = loadAll<Comment>();
    std::sort(comments.begin(), comments.end(), [](Comment &a, Comment &b) {
        const qint64 ta = toMs(a.createdAt), tb = toMs(b.createdAt);
        return ta != tb ? ta < tb : keyOf(a) < keyOf(b);
    });
    LikeIndex likes = likeIndex();
    for (auto &c : comments) {
        if (refOf(c.post) != postId)
            continue;
        const int id = keyOf(c);
        QVariantMap m;
        m["id"] = id;
        m["postId"] = postId;
        m["authorId"] = refOf(c.author);
        m["text"] = c.deleted.is() ? QString() : qstr(tx(c.content));
        m["time"] = toMs(c.createdAt);
        m["parentId"] = refOf(c.parentComment);
        m["edited"] = c.edited.is();
        m["deleted"] = c.deleted.is();
        m["likes"] = likes.byComment.count(id) ? likes.byComment[id] : QVariantList();
        out.append(m);
    }
    return out;
}

int AppService::commentCount(int postId)
{
    int n = 0;
    for (auto &c : loadAll<Comment>())
        if (refOf(c.post) == postId && !c.deleted.is())
            ++n;
    return n;
}

int AppService::addComment(int postId, const QString &text, int parentId)
{
    clearError();
    if (!requireLogin())
        return 0;
    const QString t = text.trimmed();
    if (t.isEmpty())
        return failInt(QStringLiteral("Le commentaire est vide."));
    if (t.size() > kMaxComment)
        return failInt(QStringLiteral("Commentaire trop long (%1 caractères maximum).").arg(kMaxComment));
    auto post = byId<Post>(postId);
    auto me = byId<User>(m_me);
    if (!post || !me)
        return failInt(QStringLiteral("Publication introuvable."));

    std::optional<Comment> parent;
    if (parentId > 0) {
        parent = byId<Comment>(parentId);
        if (!parent || refOf(parent->post) != postId)
            return failInt(QStringLiteral("Le commentaire cité n'appartient pas à cette publication."));
        if (parent->deleted.is())
            return failInt(QStringLiteral("Impossible de répondre à un commentaire supprimé."));
        // une réponse à une réponse reste au deuxième niveau : on la rattache au commentaire racine
        const int grand = refOf(parent->parentComment);
        if (grand > 0) {
            parent = byId<Comment>(grand);
            if (!parent)
                return failInt(QStringLiteral("Commentaire introuvable."));
        }
    }

    Comment c;
    c.post = *post;
    c.author = *me;
    if (parent)
        c.parentComment = *parent;
    c.content = str(t);
    c.createdAt = Clock::now();
    c.updatedAt = Clock::now();
    c.edited = false;
    c.deleted = false;
    if (c.save() <= 0)
        return failInt(QStringLiteral("Commentaire impossible."));
    changed();
    return keyOf(c);
}

bool AppService::editComment(int commentId, const QString &text)
{
    clearError();
    if (!requireLogin())
        return false;
    auto c = byId<Comment>(commentId);
    if (!c)
        return failBool(QStringLiteral("Commentaire introuvable."));
    if (refOf(c->author) != m_me)
        return failBool(QStringLiteral("Seul l'auteur peut modifier son commentaire."));
    if (c->deleted.is())
        return failBool(QStringLiteral("Ce commentaire a été supprimé."));
    const QString t = text.trimmed();
    if (t.isEmpty())
        return failBool(QStringLiteral("Le commentaire est vide."));
    if (t.size() > kMaxComment)
        return failBool(QStringLiteral("Commentaire trop long (%1 caractères maximum).").arg(kMaxComment));
    c->content = str(t);
    c->updatedAt = Clock::now();
    c->edited = true;
    if (c->update() <= 0)
        return failBool(QStringLiteral("Modification impossible."));
    changed();
    return true;
}

bool AppService::removeCommentInternal(int commentId)
{
    auto c = byId<Comment>(commentId);
    if (!c)
        return false;
    for (auto &l : loadAll<Like>())
        if (refOf(l.comment) == commentId)
            l.del();

    bool hasLiveReplies = false;
    std::vector<Comment> deadReplies;
    for (auto &r : loadAll<Comment>()) {
        if (refOf(r.parentComment) != commentId)
            continue;
        if (r.deleted.is())
            deadReplies.push_back(r);
        else
            hasLiveReplies = true;
    }

    if (hasLiveReplies) {
        // suppression douce : les réponses restent visibles sous « Commentaire supprimé »
        c->content = std::string(kMark);
        c->deleted = true;
        c->updatedAt = Clock::now();
        return c->update() > 0;
    }
    for (auto &r : deadReplies)
        r.del();
    const int parentId = refOf(c->parentComment);
    if (c->del() <= 0)
        return false;
    // si le parent était supprimé et n'a plus de réponses, on le retire aussi
    if (parentId > 0) {
        auto parent = byId<Comment>(parentId);
        if (parent && parent->deleted.is()) {
            bool stillHasReplies = false;
            for (auto &r : loadAll<Comment>())
                if (refOf(r.parentComment) == parentId) {
                    stillHasReplies = true;
                    break;
                }
            if (!stillHasReplies)
                parent->del();
        }
    }
    return true;
}

bool AppService::removeComment(int commentId)
{
    clearError();
    if (!requireLogin())
        return false;
    auto c = byId<Comment>(commentId);
    if (!c)
        return failBool(QStringLiteral("Commentaire introuvable."));
    if (refOf(c->author) != m_me)
        return failBool(QStringLiteral("Seul l'auteur peut supprimer son commentaire."));
    if (c->deleted.is())
        return true;
    if (!removeCommentInternal(commentId))
        return failBool(QStringLiteral("Suppression impossible."));
    changed();
    return true;
}

bool AppService::toggleCommentLike(int commentId)
{
    clearError();
    if (!requireLogin())
        return false;
    auto c = byId<Comment>(commentId);
    if (!c)
        return failBool(QStringLiteral("Commentaire introuvable."));
    if (c->deleted.is())
        return failBool(QStringLiteral("Ce commentaire a été supprimé."));
    auto me = byId<User>(m_me);
    if (!me)
        return failBool(QStringLiteral("Compte introuvable."));
    for (auto &l : loadAll<Like>()) {
        if (refOf(l.user) == m_me && refOf(l.comment) == commentId) {
            if (l.del() <= 0)
                return failBool(QStringLiteral("Action impossible."));
            changed();
            return true;
        }
    }
    Like l;
    l.user = *me;
    l.comment = *c; // post laissé vide : un « j'aime » vise un post OU un commentaire, jamais les deux
    l.createdAt = Clock::now();
    if (l.save() <= 0)
        return failBool(QStringLiteral("Action impossible."));
    changed();
    return true;
}


// Enregistrement explicite du singleton QML « AppService » (module ai.tambo.foundation.ngoma),
// exécuté au démarrage : ne dépend ni de main.cpp ni de la génération automatique.
namespace {
void registerAppService()
{
    qmlRegisterSingletonType<AppService>(
        "ai.tambo.foundation.ngoma", 1, 0, "AppService",
        [](QQmlEngine *, QJSEngine *) -> QObject * { return new AppService; });
}
}
Q_CONSTRUCTOR_FUNCTION(registerAppService)
