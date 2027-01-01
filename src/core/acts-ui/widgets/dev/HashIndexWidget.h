#pragma once

#include <QWidget>
#include <QListWidget>
#include <QLineEdit>
#include <QCheckBox>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <acts_api/api.h>

class HashIndexWidget : public QWidget {
    Q_OBJECT

public:
    HashIndexWidget(QWidget* parent = nullptr);
    ~HashIndexWidget();

private:
    void StartDownload();

    QListWidget* indexList;
    QLineEdit* customUrl;
    QCheckBox* freshCheck;
    QCheckBox* mergeCheck;
    QPushButton* downloadButton;
    QProgressBar* progressBar;
    QLabel* statusLabel;
    ActsProgressHandler progressHandler{};
};
