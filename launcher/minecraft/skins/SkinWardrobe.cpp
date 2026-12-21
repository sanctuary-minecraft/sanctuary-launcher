// SPDX-License-Identifier: GPL-3.0-only
#include "SkinWardrobe.h"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>
#include <algorithm>
#include "SkinModel.h"
#include "SkinUpload.h"
#include "minecraft/auth/Parsers.h"

namespace {
constexpr int MaxPng = 512 * 1024;
constexpr int MaxCollection = 16 * 1024 * 1024;

QImage decodeCape(const QByteArray& bytes)
{
    if (bytes.isEmpty() || bytes.size() > MaxPng) return {};
    QBuffer source;
    source.setData(bytes);
    source.open(QIODevice::ReadOnly);
    QImageReader reader(&source, "png");
    reader.setAutoDetectImageFormat(false);
    if (reader.size() != QSize(64, 32)) return {};
    return reader.read().convertToFormat(QImage::Format_ARGB32);
}

bool slimArms(const QImage& image)
{
    // Unused columns on both upper arms in a slim 64×64 layout.
    for (int y = 0; y < 12; ++y)
        for (int x = 0; x < 2; ++x)
            if (qAlpha(image.pixel(54 + x, 20 + y)) || qAlpha(image.pixel(46 + x, 52 + y)))
                return false;
    return true;
}

bool decode(SkinWardrobe::Entry& out, const QByteArray& bytes, SkinWardrobe::Arms arms)
{
    if (bytes.isEmpty() || bytes.size() > MaxPng) return false;
    QBuffer source;
    source.setData(bytes);
    source.open(QIODevice::ReadOnly);
    QImageReader reader(&source, "png");
    reader.setAutoDetectImageFormat(false);
    const auto size = reader.size();
    if (size != QSize(64, 64) && size != QSize(64, 32)) return false;
    const auto image = reader.read().convertToFormat(QImage::Format_ARGB32);
    if (image.isNull() || image.size() != size) return false;

    // Re-encode just the pixels. Neither a source path nor ancillary metadata
    // should travel to the Java profile. Preserve legacy files as classic.
    const QImage pixels(image.constBits(), 64, image.height(), image.bytesPerLine(), image.format());
    QBuffer target(&out.png);
    if (!target.open(QIODevice::WriteOnly) || !pixels.save(&target, "PNG")) return false;
    out.slim = size.height() == 64 && (arms == SkinWardrobe::Arms::Slim || (arms == SkinWardrobe::Arms::Auto && slimArms(pixels)));
    out.texture = SkinModel::improveSkin(pixels.copy());
    return true;
}

QString displayName(const QString& name)
{
    return name.simplified().left(48);
}

QString profilePath(const QDir& dir, const QString& id)
{
    // The Java profile endpoint returns the UUID without dashes.
    const QUuid uuid(id.size() == 32 ? id.mid(0, 8) + "-" + id.mid(8, 4) + "-" + id.mid(12, 4)
                                       + "-" + id.mid(16, 4) + "-" + id.mid(20) : id);
    return uuid.isNull() ? QString() : dir.absoluteFilePath(uuid.toString(QUuid::Id128) + ".json");
}
}

SkinWardrobe::SkinWardrobe(QDir directory, QNetworkAccessManager* network, QObject* parent)
    : QObject(parent), m_directory(std::move(directory)), m_network(network)
{
}

void SkinWardrobe::statusChanged(Status status)
{
    m_status = status;
    emit changed();
}

bool SkinWardrobe::load()
{
    if (m_path.isEmpty()) return false;
    QFile file(m_path);
    if (!file.exists()) return true;
    if (!file.open(QIODevice::ReadOnly) || file.size() > MaxCollection) return false;
    const auto root = QJsonDocument::fromJson(file.readAll()).object();
    if (root["version"].toInt() != 1 || !root["skins"].isArray()) return false;
    QList<Entry> entries;
    for (const auto& value : root["skins"].toArray()) {
        const auto obj = value.toObject();
        Entry entry;
        entry.name = displayName(obj["name"].toString());
        entry.favorite = obj["favorite"].toBool();
        entry.lastWorn = obj["lastWorn"].toInteger(-1);
        if (entry.name.isEmpty() || entry.lastWorn < 0 || entry.lastWorn > 253402300799999LL
            || !obj["slim"].isBool() || !obj["favorite"].isBool()
            || !decode(entry, QByteArray::fromBase64(obj["png"].toString().toLatin1()),
                       obj["slim"].toBool() ? Arms::Slim : Arms::Classic))
            return false;
        entries.append(entry);
    }
    m_entries = std::move(entries);
    return true;
}

bool SkinWardrobe::save() const
{
    if (!available() || !m_directory.mkpath(".")) return false;
    QJsonArray rows;
    for (const auto& skin : m_entries)
        rows.append(QJsonObject{{"name", skin.name}, {"slim", skin.slim}, {"favorite", skin.favorite},
                                {"lastWorn", skin.lastWorn}, {"png", QString::fromLatin1(skin.png.toBase64())}});
    const auto bytes = QJsonDocument(QJsonObject{{"version", 1}, {"skins", rows}}).toJson(QJsonDocument::Compact);
    QSaveFile file(m_path);
    return bytes.size() <= MaxCollection && file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

int SkinWardrobe::find(const Entry& entry) const
{
    for (int i = 0; i < m_entries.size(); ++i)
        if (m_entries[i].slim == entry.slim && m_entries[i].texture == entry.texture) return i;
    return -1;
}

QList<int> SkinWardrobe::history() const
{
    QList<int> rows;
    for (int i = 0; i < m_entries.size(); ++i)
        if (m_entries[i].lastWorn > 0) rows.append(i);
    std::stable_sort(rows.begin(), rows.end(), [this](int a, int b) { return m_entries[a].lastWorn > m_entries[b].lastWorn; });
    return rows;
}

void SkinWardrobe::markWorn(int index)
{
    const auto recent = history();
    if (recent.isEmpty() || recent.first() != index) {
        const qint64 latest = recent.isEmpty() ? 0 : m_entries[recent.first()].lastWorn;
        m_entries[index].lastWorn = std::max(QDateTime::currentMSecsSinceEpoch(), latest + 1);
    }
    m_current = index;
}

void SkinWardrobe::observe()
{
    const auto& skin = m_account->accountData()->minecraftProfile.skin;
    if (m_current >= 0 && m_lastData == skin.data && m_lastVariant == skin.variant) return;
    Entry entry;
    if (!decode(entry, skin.data, skin.variant.compare("SLIM", Qt::CaseInsensitive) == 0 ? Arms::Slim : Arms::Classic)) {
        m_current = -1;
        statusChanged(Status::MissingSkin);
        return;
    }
    int index = find(entry);
    m_lastData = skin.data;
    m_lastVariant = skin.variant;
    if (index >= 0 && index == m_current) return;
    if (index < 0) {
        entry.name = player() + " · " + QString::number(m_entries.size() + 1);
        index = m_entries.size();
        m_entries.append(entry);
    }
    markWorn(index);
    statusChanged(save() ? Status::Ready : Status::WriteError);
}

bool SkinWardrobe::observeCape(bool profileChanged)
{
    Cape cape;
    QString id;
    if (available()) {
        const auto& profile = m_account->accountData()->minecraftProfile;
        if (!profile.currentCape.isEmpty() && profile.capes.contains(profile.currentCape)) {
            id = profile.currentCape;
            cape = profile.capes.value(id);
        }
    }
    if (!profileChanged && id == m_capeId && m_cape.url == cape.url && m_cape.data == cape.data) return false;
    auto pending = m_capeReply;
    m_capeReply.clear();
    if (pending) pending->abort();
    m_capeId = id;
    m_cape = cape;
    m_capeImage = {};
    m_capeRequested = false;
    return true;
}

QImage SkinWardrobe::previewCape()
{
    if (!hasCape() || m_capeRequested) return m_capeImage;
    m_capeRequested = true;
    m_capeImage = decodeCape(m_cape.data);
    if (!m_capeImage.isNull() || !m_network) return m_capeImage;

    // Load only the public texture of the equipped cape. This is independent
    // of skin uploads and must never carry account credentials.
    static const QRegularExpression textureUrl(QStringLiteral(R"(^https://textures\.minecraft\.net/texture/[a-fA-F0-9]{1,64}\z)"));
    if (!textureUrl.match(m_cape.url).hasMatch()) return {};
    QNetworkRequest request{QUrl(m_cape.url)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(10000);
    auto* reply = m_network->get(request);
    m_capeReply = reply;
    reply->setReadBufferSize(MaxPng + 1);
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    connect(reply, &QNetworkReply::readyRead, reply, [reply] { if (reply->bytesAvailable() > MaxPng) reply->abort(); });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        if (m_capeReply != reply) return;
        m_capeReply.clear();
        if (reply->error() == QNetworkReply::NoError && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200)
            m_capeImage = decodeCape(reply->read(MaxPng + 1));
        emit capeChanged();
    });
    return {};
}

void SkinWardrobe::setAccount(const MinecraftAccountPtr& account)
{
    const auto path = account ? profilePath(m_directory, account->profileId()) : QString();
    if (account == m_account && path == m_path) {
        if (available() && !busy() && !account->isActive()) {
            observe();
            if (observeCape(false)) emit capeChanged();
        }
        return;
    }
    auto pending = m_reply;
    m_reply.clear();
    if (pending) pending->abort();
    m_account = account;
    m_path = path;
    m_entries.clear();
    m_lastData.clear();
    m_lastVariant.clear();
    m_current = -1;
    m_loaded = account && load();
    observeCape(true);
    emit profileChanged();
    if (available()) observe();
    else statusChanged(account ? Status::ReadError : Status::Ready);
    if (pending) emit busyChanged();
}

void SkinWardrobe::setPlaying(bool playing)
{
    if (m_playing == playing) return;
    m_playing = playing;
    emit changed();
}

bool SkinWardrobe::canWear() const
{
    return available() && !m_playing && !busy() && m_current >= 0 && m_network
        && m_account->accountType() == AccountType::MSA && m_account->ownsMinecraft()
        && m_account->accountState() == AccountState::Online && !m_account->isActive()
        && !m_account->isInUse() && !m_account->accessToken().isEmpty()
        && profilePath(m_directory, m_account->profileId()) == m_path;
}

bool SkinWardrobe::editable(int index) const
{
    return available() && !busy() && index >= 0 && index < m_entries.size();
}

int SkinWardrobe::importFile(const QString& path, Arms arms, bool wearNow)
{
    if (!available() || busy() || (wearNow && !canWear())) return -1;
    QFile file(path);
    Entry entry;
    if (!QFileInfo(file).isFile() || !file.open(QIODevice::ReadOnly) || !decode(entry, file.read(MaxPng + 1), arms)) {
        statusChanged(Status::InvalidImage);
        return -1;
    }
    int index = find(entry);
    if (index < 0) {
        entry.name = displayName(QFileInfo(file).completeBaseName());
        if (entry.name.isEmpty()) entry.name = "Skin";
        index = m_entries.size();
        m_entries.append(entry);
        if (!save()) {
            m_entries.removeLast();
            statusChanged(Status::WriteError);
            return -1;
        }
    }
    if (wearNow && index != m_current) wear(index);
    else statusChanged(Status::Imported);
    return index;
}

void SkinWardrobe::rename(int index, const QString& name)
{
    if (!editable(index)) return;
    const auto clean = displayName(name);
    if (clean.isEmpty()) return statusChanged(Status::InvalidName);
    auto& entry = m_entries[index];
    const auto previous = entry.name;
    entry.name = clean;
    if (!save()) {
        entry.name = previous;
        return statusChanged(Status::WriteError);
    }
    statusChanged(Status::Ready);
}

void SkinWardrobe::setFavorite(int index, bool favorite)
{
    if (!editable(index) || m_entries[index].favorite == favorite) return;
    m_entries[index].favorite = favorite;
    if (!save()) {
        m_entries[index].favorite = !favorite;
        return statusChanged(Status::WriteError);
    }
    statusChanged(Status::Ready);
}

void SkinWardrobe::wear(int index)
{
    if (!editable(index) || !canWear() || index == m_current) return;
    // Do not change the remote skin unless the old one is safely restorable.
    if (!save()) return statusChanged(Status::WriteError);
    send(index, false);
    statusChanged(Status::Uploading);
    emit busyChanged();
}

void SkinWardrobe::finish(Status status)
{
    m_reply.clear();
    statusChanged(status);
    emit busyChanged();
}

void SkinWardrobe::send(int index, bool checkProfile)
{
    QNetworkRequest request(checkProfile ? QUrl("https://api.minecraftservices.com/minecraft/profile") : SkinUpload::endpoint());
    request.setRawHeader("Authorization", "Bearer " + m_account->accessToken().toUtf8());
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    request.setTransferTimeout(20000);
    const auto& selected = m_entries[index];
    QHttpMultiPart* form = checkProfile ? nullptr : SkinUpload::form(selected.png, selected.variant().toLower(), nullptr);
    auto* reply = form ? m_network->post(request, form) : m_network->get(request);
    if (form) form->setParent(reply);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    connect(reply, &QNetworkReply::readyRead, reply, [reply] { if (reply->bytesAvailable() > 262144) reply->abort(); });
    connect(reply, &QNetworkReply::finished, this, [this, index, reply, checkProfile] {
        if (reply != m_reply) return;
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (code == 429) return finish(Status::RateLimited);
        if (reply->error() != QNetworkReply::NoError || code < 200 || code >= 300)
            return finish(code >= 400 && !checkProfile ? Status::Rejected : Status::Unconfirmed);
        if (m_path != profilePath(m_directory, m_account->profileId()) || m_account->isActive() || m_account->isInUse())
            return finish(Status::Unconfirmed);

        auto data = reply->readAll();
        // An empty success reply can be verified with a GET. Never replay a POST.
        if (!checkProfile && data.isEmpty()) return send(index, true);
        MinecraftProfile profile;
        const auto& entry = m_entries[index];
        auto& current = m_account->accountData()->minecraftProfile.skin;
        if (data.size() > 262144 || !Parsers::parseMinecraftProfile(data, profile)
            || profilePath(m_directory, profile.id) != m_path || profile.skin.url.isEmpty()
            || profile.skin.variant.toUpper() != entry.variant()
            || (profile.skin.url == current.url && profile.skin.variant.toUpper() == current.variant.toUpper()))
            return finish(Status::Unconfirmed);

        // Update just the skin. Capes, credentials and Sanctuary access stay untouched.
        current = profile.skin;
        current.data = entry.png;
        m_lastData = current.data;
        m_lastVariant = current.variant;
        markWorn(index);
        const bool saved = save();
        emit m_account->changed();
        finish(saved ? Status::Applied : Status::WriteError);
    });
}
