// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QWidget>
#include <QPointer>
#include <QJsonArray>
#include <QHash>
#include <QPixmap>
#include "ui/pages/BasePage.h"

class QLabel;
class QPushButton;
class QTextBrowser;
class QNetworkReply;
class QNetworkAccessManager;
class QScrollArea;
class QVBoxLayout;
class QQuickView;
class SanctuarySession;

/** Read-only view of existing site routes. Private community feeds keep their Discord session requirement. */
class SanctuaryFeed : public QWidget {
    Q_OBJECT
public:
    explicit SanctuaryFeed(const QString& kind, QWidget* parent = nullptr, QNetworkAccessManager* network = nullptr);
    void setFrench(bool french);
    void reload();
    void setSession(SanctuarySession* session);
    void setEntries(const QJsonArray& entries);
    static QUrl playerFaceUrl(const QString& name);
    static QPixmap decodePlayerFace(const QByteArray& bytes);
    static QString publicNewsArticles(const QString& html);
signals:
    void linkRequested(const QUrl& url);
private:
    QString m_kind;
    bool m_french = true;
    QLabel* m_status;
    QPushButton* m_refresh;
    QTextBrowser* m_content = nullptr;
    QString m_newsHtml;
    QVBoxLayout* m_posts = nullptr;
    QScrollArea* m_postScroll = nullptr;
    QHash<QString, QPixmap> m_faces;
    QJsonArray m_entries;
    QString m_openId;
    QString m_latestEntryId;
    QHash<QString, QPointer<QWidget>> m_details;
    QHash<QString, QPointer<QLabel>> m_titles;
    void loadPhoto(const QString& id, QLabel* label);
    void applyAppearance();
    void loadFace(const QString& author, QLabel* label);
    void status(const QString& message, bool attention = false);
    void setContent(const QString& content, bool html = false);
    QPointer<QNetworkReply> m_reply;
    QPointer<QNetworkAccessManager> m_network;
    QPointer<SanctuarySession> m_session;
    int m_generation = 0;
};

class SanctuaryNewsPage : public QWidget, public BasePage {
    Q_OBJECT
public:
    explicit SanctuaryNewsPage(QWidget* parent = nullptr);
    QString id() const override { return "news"; }
    QString displayName() const override { return "Actualités"; }
    QIcon icon() const override { return QIcon(":/sanctuary/icon.png"); }
    void openedImpl() override;
    void setFrench(bool french);
signals:
    void linkRequested(const QUrl& url);
private:
    SanctuaryFeed* m_feed;
};

class SanctuarySitePage : public QWidget, public BasePage {
    Q_OBJECT
public:
    enum class Section { Map, Wiki };
    SanctuarySitePage(Section section, SanctuarySession* session, QWidget* parent = nullptr);
    ~SanctuarySitePage() override;
    QString id() const override;
    QString displayName() const override;
    QIcon icon() const override { return QIcon(":/sanctuary/icon.png"); }
    void setFrench(bool french);
    void openedImpl() override;
    void closedImpl() override { m_open = false; }

private slots:
    void pageReady(const QUrl& url);
    void pageFailed();

private:
    void reload();
    bool createBrowser();
    void navigate(const QUrl& url);
    bool evaluate(const QString& script);
    void setStatus(const QString& message);
    QString text(const char* fr, const char* en) const;
    Section m_section;
    SanctuarySession* m_session;
    QWidget* m_container = nullptr;
#ifdef Q_OS_WIN
    void* m_browser = nullptr;
#else
    QQuickView* m_browser = nullptr;
#endif
    QUrl m_url;
    QPushButton *m_connect, *m_reload, *m_back;
    QLabel* m_status;
    QPointer<QNetworkReply> m_ticket;
    bool m_open = false;
    bool m_loaded = false;
    bool m_french = true;
};
