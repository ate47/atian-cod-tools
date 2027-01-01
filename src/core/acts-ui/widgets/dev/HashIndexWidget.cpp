#include <ui_includes.hpp>
#include "HashIndexWidget.h"
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrent>
#include <QFutureWatcher>
#include <acts_api/hash.h>
#include <acts_api/config.h>
#include <config_ui.hpp>

UI_CONFIG_VAL(cfgUiHashIndexUrl, "ui.hashindex.url", QString(""), "hash index custom url");
UI_CONFIG_VAL(cfgUiHashIndexFresh, "ui.hashindex.fresh", false, "hash index remove previous indexes");
UI_CONFIG_VAL(cfgUiHashIndexMerge, "ui.hashindex.merge", true, "hash index merge after download");

namespace {
    // config path of the selection of an index, the default value is the default selection of the index
    QByteArray GetIndexConfigPath(const QString& id) { return ("ui.hashindex.index." + id).toUtf8(); }
} // namespace

HashIndexWidget::HashIndexWidget(QWidget* parent) : QWidget(parent) {
    setWindowTitle(tr("Hash Index Downloader"));
    setMinimumWidth(500);

    QVBoxLayout* layout{ new QVBoxLayout(this) };

    layout->addWidget(new QLabel(tr("Hash indexes to download"), this));

    indexList = new QListWidget(this);
    ActsAPIHash_GetHashIndexes(
        [](const ActsAPIHash_HashIndex* idx, void* ud) -> bool {
            QListWidget* list{ (QListWidget*)ud };
            QListWidgetItem* item{ new QListWidgetItem(QString("%1 - %2").arg(idx->id, idx->desc), list) };
            item->setData(Qt::UserRole, QString::fromUtf8(idx->id));
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            // the ignored indexes are alternative formats, they aren't part of the default download
            bool checked{ ActsAPIConfig_GetBool(GetIndexConfigPath(idx->id).constData(), !idx->ignored) };
            item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
            return true;
        },
        indexList
    );
    layout->addWidget(indexList);
    // connected after the population to only store the user changes
    connect(indexList, &QListWidget::itemChanged, this, [](QListWidgetItem* item) {
        QString id{ item->data(Qt::UserRole).toString() };
        ActsAPIConfig_SetBool(GetIndexConfigPath(id).constData(), item->checkState() == Qt::Checked);
        ActsAPIConfig_SaveConfig();
    });

    customUrl = new QLineEdit(this);
    customUrl->setPlaceholderText(tr("Custom index URL (optional)"));
    layout->addWidget(customUrl);

    freshCheck = new QCheckBox(tr("Remove the previous indexes first"), this);
    mergeCheck = new QCheckBox(tr("Merge the indexes after the download"), this);
    layout->addWidget(freshCheck);
    layout->addWidget(mergeCheck);

    cfgUiHashIndexUrl.Bind(customUrl);
    cfgUiHashIndexFresh.Bind(freshCheck);
    cfgUiHashIndexMerge.Bind(mergeCheck);

    downloadButton = new QPushButton(tr("Download"), this);
    layout->addWidget(downloadButton);

    progressBar = new QProgressBar(this);
    progressBar->setRange(0, 1000);
    progressBar->setValue(0);
    layout->addWidget(progressBar);

    statusLabel = new QLabel(this);
    statusLabel->setAlignment(Qt::AlignCenter);
    statusLabel->setWordWrap(true);
    layout->addWidget(statusLabel);

    progressHandler.ud = this;
    progressHandler.handler = [](float progress, const char* message, void* ud) {
        HashIndexWidget* w{ (HashIndexWidget*)ud };
        QString msg{ QString::fromUtf8(message) };
        QMetaObject::invokeMethod(w, [w, progress, msg]() {
            w->progressBar->setValue((int)(progress * 1000));
            w->statusLabel->setText(msg);
        });
    };

    connect(downloadButton, &QPushButton::clicked, this, [this] { StartDownload(); });
}

HashIndexWidget::~HashIndexWidget() {}

void HashIndexWidget::StartDownload() {
    QList<QByteArray> ids{};
    for (int i = 0; i < indexList->count(); i++) {
        QListWidgetItem* item{ indexList->item(i) };
        if (item->checkState() == Qt::Checked) {
            ids.append(item->data(Qt::UserRole).toString().toUtf8());
        }
    }
    QString url{ customUrl->text().trimmed() };
    if (!url.isEmpty()) {
        ids.append(url.toUtf8());
    }
    if (ids.isEmpty()) {
        statusLabel->setText(tr("No hash index selected"));
        return;
    }

    bool fresh{ freshCheck->isChecked() };
    bool merge{ mergeCheck->isChecked() };

    downloadButton->setEnabled(false);
    progressBar->setValue(0);
    statusLabel->setText(tr("Downloading..."));

    QFuture<QString> future = QtConcurrent::run([this, ids, fresh, merge]() -> QString {
        std::vector<const char*> idsPtr{};
        for (const QByteArray& id : ids) {
            idsPtr.push_back(id.constData());
        }
        ActsAPIHash_DownloadHashIndexesOption options{};
        options.structSize = sizeof(options);
        options.ids = idsPtr.data();
        options.idsCount = idsPtr.size();
        options.fresh = fresh;
        options.merge = merge;
        options.progress = &progressHandler;
        ActsAPIHash_DownloadHashIndexes(&options);
        return QString::fromUtf8(ActsGetAPILastMessage());
    });

    QFutureWatcher<QString>* watcher{ new QFutureWatcher<QString>(this) };
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher]() {
        statusLabel->setText(watcher->result());
        downloadButton->setEnabled(true);
        watcher->deleteLater();
    });
    watcher->setFuture(future);
}

ADD_UI_TOOL(HashIndexWidget, "Hash Index Downloader", "Utilities");
