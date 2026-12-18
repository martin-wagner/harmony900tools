// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <QMainWindow>

#include <DockManager.h>

#include "ui/logViewer.h"
#include "ui/settings.h"
#include "ui/concordConnection.h"
#include "ui/devices/deviceEditor.h"
#include "ui/activities/activityEditor.h"
#include "ui/database/devicePickaxeWidget.h"
#include "ui/database/deviceSearchWidget.h"
#include "ui/database/importWidget.h"
#include "ui/updatechecker.h"
#include "lib/users.h"
#include "lib/undo.h"
#include "context.h"
#include "document/config.h"
#include "document/files/database/database.h"
#include "document/files/database/importer.h"
#include "models/deviceListModel.h"
#include "models/activityListModel.h"

class QAction;
class QMenu;
class QPlainTextEdit;
class QSessionManager;
class QVBoxLayout;

class Concord;

class MainWindow: public QMainWindow
{
  Q_OBJECT

  protected:
    int logLevel = -1;

  public:
    MainWindow(bool haveLogLevel, int logLevel);

    void loadFile(const QString &fileName);

  protected:
    void closeEvent(QCloseEvent *event) override;

  public slots:
    void onRequestQuit();

  private slots:
    void newFile();
    void open();
    bool save();
    bool saveAs();
    void import();
    void about();
    void documentWasModified();
    void commitData(QSessionManager&);
    void showSettings();
    void applySettings();
    void resetSettings();
    void showDatabaseDownloader();
    void updateDatabase(const document::files::DatabasePaths &paths);
    void showDatabaseSearch();
    void showDatabasePickaxe();
    void checkForUpdate();
    //ads view stuff
    void onLockUI(bool locked);
    void onSaveView();
    void onLoadView();
    void onLoadDefaultView();
    void onDeleteView();
    void onCopyViewToClipboard();
    void onDoImport(const std::vector<uint8_t> &data);

  private:
    void createStatusBar();
    void createLog();
    void createData();
    void createAds();
    void createWidgets();
    void createActions();
    void readSettings();
    void writeSettings();
    bool maybeSave();
    bool saveFile(const QString &fileName);
    void setCurrentFile(const QString &fileName);
    QString infoText();
    QString strippedName(const QString &fullFileName);
    void clearModelView();
    void updateModelView();
    void setTitle(const QString &append = "");
    bool importData(const std::vector<uint8_t> &data);
    void enableQueryButton();
    void enablePickaxeButton();

    document::files::Database* ensureDatabase();
    void createDeviceSearchWidget();
    void createDevicePickaxeWidget();

  private:
    ads::CDockManager* dockManager;
    QMenu *dockMenu;
    QAction *lockAction;

  private:
    LogViewer *log;
    Settings *settings;
    lib::UserLevel *user;
    std::unique_ptr<Context> ctx;

    lib::UndoStack undo;

    Concord *concord = nullptr;
    document::Config *config = nullptr;
    QString curFile;

    // Created on first use by either database search widget.
    document::files::Database *database = nullptr;

    editors::DeviceEditor *deviceEditor = nullptr;
    editors::ActivityEditor *activityEditor = nullptr;
    models::DeviceModel *deviceModel = nullptr;
    models::ActivityModel *activityModel = nullptr;

    ads::CDockWidget *dockImport = nullptr;
    database::ImportWidget *importWidget = nullptr;

    ads::CDockWidget *dockDeviceSearch = nullptr;
    database::DeviceSearchWidget *deviceSearchWidget = nullptr;
    QVBoxLayout *deviceSearchLayout = nullptr;

    ads::CDockWidget *dockDevicePickaxe = nullptr;
    database::DevicePickaxeWidget *devicePickaxeWidget = nullptr;
    QVBoxLayout *devicePickaxeLayout = nullptr;

    ConcordConnection *concordConnection;

    UpdateChecker *updateChecker = nullptr;

  private:
    QAction *queryAct = nullptr;
    QAction *pickaxeAct = nullptr;
};
