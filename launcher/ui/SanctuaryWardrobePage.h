// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QWidget>
#include "ui/pages/BasePage.h"

class QComboBox;
class QLabel;
class QPushButton;
class QScrollArea;
class SkinWardrobe;
class WardrobeScene;

class SanctuaryWardrobePage final : public QWidget, public BasePage {
    Q_OBJECT
public:
    explicit SanctuaryWardrobePage(SkinWardrobe* wardrobe, QWidget* parent = nullptr);
    QString id() const override { return "wardrobe"; }
    QString displayName() const override { return text("Garde-robe", "Wardrobe"); }
    QIcon icon() const override { return QIcon(":/sanctuary/wardrobe.svg"); }
    void openedImpl() override;
    void setFrench(bool french);
signals:
    void connectRequested();
private:
    QString text(const char* fr, const char* en) const;
    QString statusText() const;
    void chooseFile(bool wearNow);
    void refresh();
    void showPreview();
    void selectSkin(int index);
    void rebuildCollection();
    void applyAppearance();

    SkinWardrobe* m_wardrobe;
    bool m_french = true;
    int m_tab = 0;
    int m_selection = -1;
    int m_profileGeneration = 0;
    QLabel *m_head, *m_profile, *m_scope, *m_name, *m_model, *m_status;
    QLabel* m_rotateHint;
    QPushButton *m_login, *m_import, *m_upload, *m_rename, *m_wear;
    QPushButton *m_wide, *m_slim, *m_cape;
    QList<QPushButton*> m_tabs;
    QComboBox* m_arms;
    QWidget* m_body;
    WardrobeScene* m_scene;
    QScrollArea* m_scroll;
};
