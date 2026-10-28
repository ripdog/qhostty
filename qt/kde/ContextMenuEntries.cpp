#include "ContextMenuEntries.h"

#include <KApplicationTrader>
#include <KDialogJobUiDelegate>
#include <KIO/ApplicationLauncherJob>
#include <KIO/OpenUrlJob>
#include <KLocalizedString>
#include <KOpenWithDialog>
#include <KService>

#include <QAction>
#include <QIcon>
#include <QMenu>
#include <QUrl>

namespace qhosttykde {

namespace {

const QString directoryMimeType = QStringLiteral("inode/directory");

// The working directory is reported as a path or, after OSC 7, as a URL.
QUrl folderUrl(const QString& directory) {
  if (directory.isEmpty()) {
    return {};
  }
  if (directory.startsWith(QStringLiteral("file://"))) {
    return QUrl(directory);
  }
  return QUrl::fromLocalFile(directory);
}

QAction* addBindingEntry(QMenu* menu,
                         const QString& text,
                         const QString& icon,
                         const QString& binding,
                         const ContextMenuContext& context) {
  QAction* action = menu->addAction(QIcon::fromTheme(icon), text);
  action->setProperty(bindingProperty, binding);
  QObject::connect(action, &QAction::triggered, action,
                   [context, binding]() { context.runBinding(binding); });
  return action;
}

void launch(const KService::Ptr& service, const QUrl& url, QWidget* parent) {
  auto* job = new KIO::ApplicationLauncherJob(service, parent);
  job->setUrls({url});
  job->setUiDelegate(new KDialogJobUiDelegate(
      KJobUiDelegate::AutoHandlingEnabled, parent));
  job->start();
}

void populateOpenWith(QMenu* menu, const QUrl& url) {
  menu->clear();
  QWidget* parent = menu->parentWidget();
  for (const KService::Ptr& service :
       KApplicationTrader::queryByMimeType(directoryMimeType)) {
    QAction* action =
        menu->addAction(QIcon::fromTheme(service->icon()), service->name());
    QObject::connect(action, &QAction::triggered, menu,
                     [service, url, parent]() { launch(service, url, parent); });
  }
  if (!menu->isEmpty()) {
    menu->addSeparator();
  }
  QAction* other = menu->addAction(QIcon::fromTheme(QStringLiteral("system-run")),
                                   i18n("Other Application…"));
  QObject::connect(other, &QAction::triggered, menu, [url, parent]() {
    KOpenWithDialog dialog({url}, parent);
    if (dialog.exec() != QDialog::Accepted) {
      return;
    }
    KService::Ptr service = dialog.service();
    if (!service) {
      // A command typed into the dialog that matches no installed service.
      service = new KService(dialog.text(), dialog.text(), QString());
    }
    launch(service, url, parent);
  });
}

}  // namespace

std::function<void()> addContextMenuEntries(QMenu* menu,
                                            const ContextMenuContext& context) {
  // Build the entries in a scratch menu, then move them to after Paste.
  QMenu scratch;
  QWidget* parent = menu->parentWidget();

  scratch.addSeparator();
  QAction* fileManager = scratch.addAction(
      QIcon::fromTheme(QStringLiteral("system-file-manager")),
      i18n("Open File Manager"));
  QObject::connect(fileManager, &QAction::triggered, menu, [context, parent]() {
    const QUrl url = folderUrl(context.workingDirectory());
    if (!url.isValid()) {
      return;
    }
    auto* job = new KIO::OpenUrlJob(url, directoryMimeType, parent);
    job->setUiDelegate(new KDialogJobUiDelegate(
        KJobUiDelegate::AutoHandlingEnabled, parent));
    job->start();
  });

  auto* openWith = new QMenu(i18n("Open Folder With"), menu);
  openWith->setObjectName(QStringLiteral("qhostty-kde-open-folder-with-menu"));
  openWith->setIcon(QIcon::fromTheme(QStringLiteral("document-open-folder")));
  QObject::connect(openWith, &QMenu::aboutToShow, openWith,
                   [openWith, context]() {
                     populateOpenWith(openWith,
                                      folderUrl(context.workingDirectory()));
                   });
  QAction* openWithAction = scratch.addMenu(openWith);

  scratch.addSeparator();
  addBindingEntry(&scratch, i18n("Find…"), QStringLiteral("edit-find"),
                  QStringLiteral("start_search"), context);

  auto* scrollback = new QMenu(i18n("Scrollback"), menu);
  scrollback->setObjectName(QStringLiteral("qhostty-kde-scrollback-menu"));
  scrollback->setIcon(QIcon::fromTheme(QStringLiteral("view-history")));
  addBindingEntry(scrollback, i18n("Scroll to Top"),
                  QStringLiteral("go-top"), QStringLiteral("scroll_to_top"),
                  context);
  addBindingEntry(scrollback, i18n("Scroll to Bottom"),
                  QStringLiteral("go-bottom"),
                  QStringLiteral("scroll_to_bottom"), context);
  scrollback->addSeparator();
  addBindingEntry(scrollback, i18n("Previous Prompt"),
                  QStringLiteral("go-up"), QStringLiteral("jump_to_prompt:-1"),
                  context);
  addBindingEntry(scrollback, i18n("Next Prompt"), QStringLiteral("go-down"),
                  QStringLiteral("jump_to_prompt:1"), context);
  scratch.addMenu(scrollback);

  QAction* readOnly = addBindingEntry(
      &scratch, i18n("Read-Only"), QStringLiteral("object-locked"),
      QStringLiteral("toggle_readonly"), context);
  readOnly->setCheckable(true);
  readOnly->setObjectName(QStringLiteral("qhostty-kde-read-only"));
  scratch.addSeparator();

  // Insert after Paste, before whatever follows it.
  const QList<QAction*> existing = menu->actions();
  QAction* before = nullptr;
  for (qsizetype index = 0; index + 1 < existing.size(); ++index) {
    if (existing[index]->data().toString() ==
        QStringLiteral("paste_from_clipboard")) {
      before = existing[index + 1];
      break;
    }
  }
  const QList<QAction*> entries = scratch.actions();
  for (QAction* entry : entries) {
    scratch.removeAction(entry);
    if (entry->menu() == nullptr) {
      // A submenu's own action lives and dies with the submenu, which is
      // already a child of the real menu.
      entry->setParent(menu);
    }
    menu->insertAction(before, entry);
  }

  return [=]() {
    const bool hasFolder = folderUrl(context.workingDirectory()).isValid();
    fileManager->setEnabled(hasFolder);
    openWithAction->setEnabled(hasFolder);
    readOnly->setChecked(context.readOnly());
  };
}

}  // namespace qhosttykde
