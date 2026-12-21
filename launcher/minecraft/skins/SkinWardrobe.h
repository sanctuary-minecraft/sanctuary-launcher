// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QDir>
#include <QImage>
#include <QPointer>
#include "minecraft/auth/MinecraftAccount.h"

class QNetworkAccessManager;

// Only the verified Java profile is bound. The collection contains image data,
// display names, variants, favorites and the most recent wear time per skin.
class SkinWardrobe final : public QObject {
    Q_OBJECT
public:
    enum class Arms { Auto, Classic, Slim };
    enum class Status { Ready, InvalidImage, InvalidName, ReadError, WriteError, MissingSkin, Uploading,
                        Rejected, RateLimited, Unconfirmed, Applied, Imported };
    struct Entry {
        QString name;
        QByteArray png;
        QImage texture;
        bool slim = false;
        bool favorite = false;
        qint64 lastWorn = 0;
        QString variant() const { return slim ? "SLIM" : "CLASSIC"; }
    };

    SkinWardrobe(QDir directory, QNetworkAccessManager* network, QObject* parent = nullptr);
    void setAccount(const MinecraftAccountPtr& account);
    void setPlaying(bool playing);
    bool busy() const { return !m_reply.isNull(); }
    bool canWear() const;
    bool available() const { return m_account && m_loaded; }
    QString player() const { return m_account ? m_account->profileName() : QString(); }
    const QList<Entry>& entries() const { return m_entries; }
    int current() const { return m_current; }
    Status status() const { return m_status; }
    QList<int> history() const;
    int importFile(const QString& path, Arms arms, bool wearNow);
    void setFavorite(int index, bool favorite);
    void rename(int index, const QString& name);
    void wear(int index);
    bool hasCape() const { return !m_capeId.isEmpty(); }
    bool loadingCape() const { return !m_capeReply.isNull(); }
    QImage previewCape();
signals:
    void capeChanged();
    void profileChanged();
    void changed();
    void busyChanged();
private:
    void statusChanged(Status status);
    bool load();
    bool save() const;
    void observe();
    bool observeCape(bool profileChanged);
    void markWorn(int index);
    void send(int index, bool checkProfile);
    void finish(Status status);
    int find(const Entry& entry) const;
    bool editable(int index) const;
    QDir m_directory;
    QNetworkAccessManager* m_network;
    MinecraftAccountPtr m_account;
    QPointer<QNetworkReply> m_reply;
    QPointer<QNetworkReply> m_capeReply;
    QString m_capeId;
    Cape m_cape;
    QImage m_capeImage;
    bool m_capeRequested = false;
    QString m_path;
    QByteArray m_lastData;
    QString m_lastVariant;
    QList<Entry> m_entries;
    int m_current = -1;
    bool m_loaded = false;
    bool m_playing = false;
    Status m_status = Status::Ready;
};
