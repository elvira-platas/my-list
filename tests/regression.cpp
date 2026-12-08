#define main todo_application_main
#include "../main.cpp"
#undef main
#include <QtTest/QTest>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <cstdlib>

static void check(bool condition, const char *message)
{
    if (!condition) { qCritical("FAIL: %s", message); std::exit(1); }
}

int main(int argc, char **argv)
{
    QTemporaryDir sandbox;
    qputenv("XDG_DATA_HOME", sandbox.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", sandbox.path().toUtf8());
    QApplication app(argc, argv);
    configureApplication(app);
#ifdef MY_LIST_STABLE
    const QString expectedName = QStringLiteral("writer-todo");
    const QString otherName = QStringLiteral("writer-todo-lab");
    const QString expectedTitle = QStringLiteral("My List");
#else
    const QString expectedName = QStringLiteral("writer-todo-lab");
    const QString otherName = QStringLiteral("writer-todo");
    const QString expectedTitle = QStringLiteral("My List Lab");
#endif
    check(app.applicationName() == expectedName, "correct application identity");
    check(app.desktopFileName() == expectedName, "separate desktop identity");
    const QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/tasks.json";
    check(path == sandbox.path() + "/Elvira/" + expectedName + "/tasks.json", "isolated task path");
    check(QSettings().fileName() == sandbox.path() + "/Elvira/" + expectedName + ".conf", "isolated settings path");
    QDir().mkpath(QFileInfo(path).absolutePath());
    const QString otherPath = sandbox.path() + "/Elvira/" + otherName + "/tasks.json";
    const QString otherSettingsPath = sandbox.path() + "/Elvira/" + otherName + ".conf";
    QDir().mkpath(QFileInfo(otherPath).absolutePath());
    const QByteArray otherTasks = R"([{"html":"Keep the other list intact","done":true}])";
    const QByteArray otherSettings = "[General]\nrowOpacity=19\ndefaultTaskSize=31\n";
    for (const auto &fixture : {qMakePair(otherPath, otherTasks), qMakePair(otherSettingsPath, otherSettings)}) {
        QFile file(fixture.first);
        check(file.open(QIODevice::WriteOnly) && file.write(fixture.second) == fixture.second.size(), "write other profile fixture");
    }
    const QByteArray original = R"([{"html":"First","done":true},{"html":"Second","done":false},{"html":"Third","done":true}])";
    auto write = [&](const QByteArray &data) { QFile f(path); check(f.open(QIODevice::WriteOnly), "open fixture"); f.write(data); };
    auto read = [&] { QFile f(path); check(f.open(QIODevice::ReadOnly), "read fixture"); return f.readAll(); };
    write(original);
    {
        TodoWindow window;
        window.show();
        window.activateWindow();
        QTest::qWait(50);
        check(window.windowTitle() == expectedTitle, "profile is clear in the window title");
#ifdef MY_LIST_STABLE
        check(!window.findChild<QLabel *>("labBadge"), "everyday window has no lab badge");
#else
        auto *badge = window.findChild<QLabel *>("labBadge");
        check(badge && badge->isVisible(), "lab badge is visible");
        auto *compact = window.findChild<QToolButton *>("compactMode");
        compact->setChecked(true);
        check(badge->isVisible(), "lab badge remains visible in compact mode");
        compact->setChecked(false);
#endif
        auto *list = window.findChild<QListWidget *>("taskList");
        check(list && list->count() == 3, "restore every task");
        check(read() == original, "loading completed tasks must not write file");
        auto *first = dynamic_cast<TaskRow *>(list->itemWidget(list->item(0)));
        auto *last = dynamic_cast<TaskRow *>(list->itemWidget(list->item(2)));
        check(first->checkBox->isChecked() && last->checkBox->isChecked(), "restore completion");
        const QRect completionArea = first->checkBox->rect();
        const QPoint completionCenter = completionArea.center();
        for (const QPoint point : {completionCenter, QPoint(2, completionCenter.y()),
                                   QPoint(completionArea.right() - 2, completionCenter.y()),
                                   QPoint(completionCenter.x(), 2),
                                   QPoint(completionCenter.x(), completionArea.bottom() - 2)}) {
            QTest::mouseClick(first->checkBox, Qt::LeftButton, Qt::NoModifier, point);
            check(!first->checkBox->isChecked(), "full completion target accepts clicks");
            check(!QJsonDocument::fromJson(read()).array().at(0).toObject().value("done").toBool(),
                  "completion from the padded target is saved");
            QTest::mouseClick(first->checkBox, Qt::LeftButton, Qt::NoModifier, point);
            check(first->checkBox->isChecked(), "full completion target accepts repeat clicks");
        }
        QAction *transparent = nullptr;
        for (auto *box : window.findChildren<QAction *>())
            if (box->text() == "Transparent background") transparent = box;
        check(transparent && transparent->isChecked(), "transparent by default");
        transparent->setChecked(false);
        first->editor->setFocus();
        QTest::qWait(10);
        check(list->currentItem() == list->item(0), "editing selects correct row");
        first->editor->selectAll();
        for (auto *button : window.findChildren<QToolButton *>())
            if (button->text() == "B") button->click();
        check(first->editor->currentCharFormat().fontWeight() == QFont::Bold, "format active editor");
        check(last->editor->currentCharFormat().fontWeight() != QFont::Bold, "other editor unaffected");
        QTest::keyClick(first->editor, Qt::Key_N, Qt::ControlModifier);
        check(list->count() == 4, "new-task shortcut from editor");
        check(QJsonDocument::fromJson(read()).array().size() == 4, "new task saved immediately");
        auto *second = dynamic_cast<TaskRow *>(list->itemWidget(list->item(1)));
        auto *fourth = dynamic_cast<TaskRow *>(list->itemWidget(list->item(3)));
        check(!first->focusButton->isEnabled(), "completed tasks cannot be current");
        second->focusButton->click();
        check(second->focusButton->isChecked(), "mark current task");
        fourth->focusButton->click();
        check(!second->focusButton->isChecked() && fourth->focusButton->isChecked(), "only one current task");
        fourth->focusButton->click();
        check(!fourth->focusButton->isChecked(), "clear current task by clicking again");
        second->focusButton->click();
        check(QJsonDocument::fromJson(read()).array().at(1).toObject().value("inProgress").toBool(), "current task saved");
        auto *restore = window.findChild<QToolButton *>("restoreTask");
        const QString firstHtml = first->editor->toHtml();
        first->removeButton->click();
        QTest::qWait(10);
        check(list->count() == 3 && !restore->isHidden(), "deletion offers restore");
        restore->click();
        first = dynamic_cast<TaskRow *>(list->itemWidget(list->item(0)));
        check(list->count() == 4 && first->editor->toHtml() == firstHtml && first->checkBox->isChecked(), "restore position formatting and completion");
        second->removeButton->click();
        restore->click();
        second = dynamic_cast<TaskRow *>(list->itemWidget(list->item(1)));
        check(second->focusButton->isChecked(), "restore current-task highlight");
        check(restore->isHidden(), "restore action consumed");
        check(QJsonDocument::fromJson(read()).array().size() == 4, "restoration saved");
        window.close();
    }
    {
        TodoWindow window;
        for (auto *box : window.findChildren<QAction *>())
            if (box->text() == "Transparent background") check(!box->isChecked(), "remember transparent preference");
        check(window.findChild<QListWidget *>("taskList")->count() == 4, "saved tasks reload");
        auto *list = window.findChild<QListWidget *>("taskList");
        auto *second = dynamic_cast<TaskRow *>(list->itemWidget(list->item(1)));
        check(second->focusButton->isChecked(), "current task restored");
        second->checkBox->setChecked(true);
        check(!second->focusButton->isChecked() && !second->focusButton->isEnabled(), "completion clears current task");
        check(!QJsonDocument::fromJson(read()).array().at(1).toObject().value("inProgress").toBool(), "completion saves cleared highlight");
        window.close();
    }
    write(R"([{"html":"Only task","done":false}])");
    {
        TodoWindow window;
        auto *list = window.findChild<QListWidget *>("taskList");
        auto *restore = window.findChild<QToolButton *>("restoreTask");
        auto *compact = window.findChild<QToolButton *>("compactMode");
        compact->setChecked(true);
        auto *row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(0)));
        row->removeButton->click();
        check(!restore->isHidden(), "restore available in compact mode");
        restore->click();
        row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(0)));
        check(list->count() == 1 && row->editor->toPlainText() == "Only task", "restore last task without extra blank");
        row->removeButton->click();
        auto *replacement = dynamic_cast<TaskRow *>(list->itemWidget(list->item(0)));
        replacement->editor->insertPlainText("New work");
        restore->click();
        check(list->count() == 2, "keep edited replacement when restoring");
        check(dynamic_cast<TaskRow *>(list->itemWidget(list->item(1)))->editor->toPlainText() == "New work", "new text preserved");
        window.close();
    }
    write(R"([{"html":"Done","done":true},{"html":"Working","done":false}])");
    {
        TodoWindow window;
        auto *list = window.findChild<QListWidget *>("taskList");
        auto *filter = window.findChild<QToolButton *>("completedTasks");
        check(filter->toolTip() == "Hide completed (1)", "completed count shown");
        filter->click();
        check(list->item(0)->isHidden() && !list->item(1)->isHidden(), "filter hides only completed tasks");
        auto *row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(1)));
        row->checkBox->setChecked(true);
        check(list->item(1)->isHidden() && filter->toolTip() == "Show completed (2)", "completion updates filter and count");
        check(list->currentItem() == nullptr, "hidden task is not selected for deletion");
        window.close();
        check(QJsonDocument::fromJson(read()).array().size() == 2, "hidden tasks remain saved");
    }
    {
        TodoWindow window;
        auto *list = window.findChild<QListWidget *>("taskList");
        auto *filter = window.findChild<QToolButton *>("completedTasks");
        check(filter->isChecked() && list->item(0)->isHidden() && list->item(1)->isHidden(), "filter restored after restart");
        filter->click();
        check(!list->item(0)->isHidden() && !list->item(1)->isHidden(), "show completed restores visibility");
        auto *row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(0)));
        row->removeButton->click();
        filter->click();
        window.findChild<QToolButton *>("restoreTask")->click();
        check(!list->item(0)->isHidden() && list->count() == 2, "restored completed task is visible");
        window.close();
    }
    write(R"([{"html":"<b><i>Formatted</i></b>","done":true},{"html":"Plain","done":false}])");
    {
        TodoWindow window;
        auto *list = window.findChild<QListWidget *>("taskList");
        window.findChild<QToolButton *>("completedTasks")->setChecked(true);
        window.findChild<QToolButton *>("allTasksLarger")->click();
        for (int i = 0; i < list->count(); ++i) {
            auto *row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(i)));
            QTextCursor cursor(row->editor->document());
            cursor.movePosition(QTextCursor::NextCharacter);
            check(cursor.charFormat().fontPointSize() == 18, "global size includes hidden tasks");
            if (i == 0)
                check(cursor.charFormat().fontWeight() == QFont::Bold && cursor.charFormat().fontItalic(), "global size preserves bold and italic");
        }
        check(list->item(0)->isHidden(), "global size preserves filter");
        window.close();
    }
    {
        TodoWindow window;
        auto *list = window.findChild<QListWidget *>("taskList");
        auto *row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(1)));
        QTextCursor cursor(row->editor->document());
        cursor.movePosition(QTextCursor::NextCharacter);
        check(cursor.charFormat().fontPointSize() == 18, "global size saved in task data");
        window.findChild<QToolButton *>("addTask")->click();
        row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(list->count() - 1)));
        check(row->editor->currentCharFormat().fontPointSize() == 18, "new tasks inherit size after restart");
        window.close();
    }
    write(R"([{"html":"A long task with several words to wrap while changing font sizes repeatedly.","done":false}])");
    {
        TodoWindow window;
        window.show();
        window.activateWindow();
        auto *compact = window.findChild<QToolButton *>("compactMode");
        compact->setChecked(false);
        check(!window.windowFlags().testFlag(Qt::FramelessWindowHint), "full view uses native decorations");
        const WId originalWindow = window.winId();
        QSignalSpy visibilityChanges(window.windowHandle(), &QWindow::visibleChanged);
        compact->setChecked(true);
        check(window.isVisible() && !window.windowFlags().testFlag(Qt::FramelessWindowHint),
              "compact view keeps native decorations");
        compact->setChecked(false);
        check(window.winId() == originalWindow && visibilityChanges.isEmpty(),
              "mode switches keep native window mapped without recreation");
        auto *list = window.findChild<QListWidget *>("taskList");
        auto *row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(0)));
        auto *size = window.findChild<QSpinBox *>("fontSize");
        QToolButton *bold = nullptr;
        QToolButton *italic = nullptr;
        for (auto *button : window.findChildren<QToolButton *>()) {
            if (button->text() == "B") bold = button;
            if (button->text() == "I") italic = button;
        }
        for (int i = 0; i < 30; ++i) {
            row->editor->setFocus();
            row->editor->selectAll();
            size->setFocus();
            size->setValue(i % 2 ? 12 : 48);
            bold->click();
            italic->click();
            QTest::qWait(5);
        }
        QTest::qWait(100);
        QSignalSpy layoutChanges(list->model(), &QAbstractItemModel::dataChanged);
        QTest::qWait(150);
        check(layoutChanges.count() < 5, "row layout settles after repeated formatting");
        auto *menu = window.findChild<QWidget *>("settingsPanel");
        window.findChild<QToolButton *>("appearanceSettings")->click();
        check(menu->isVisible() && !menu->isWindow(), "settings share the application surface");
        QTest::qWait(20);
        check(!menu->testAttribute(Qt::WA_TranslucentBackground), "settings popup uses an opaque window surface");
        const auto initialPixels = menu->grab().toImage();
        for (int y = 20; y < initialPixels.height() - 20; y += 20)
            check(initialPixels.pixelColor(4, y).alpha() == 255, "menu background opaque before pointer movement");
        for (int i = 0; i < 4; ++i) {
            QTest::mouseMove(menu, QPoint(50, 30 + i * 30));
            QTest::qWait(10);
            const auto pixels = menu->grab().toImage();
            check(pixels.pixelColor(4, pixels.height() / 2).alpha() == 255, "menu surface remains opaque during hover");
        }
        menu->hide();
        window.close();
    }
    write(R"([{"html":"<p style='font-size:16pt'>Feed the dragon</p>","done":false}])");
    auto checkDragonFormatting = [](QTextEdit *editor) {
        auto at = [editor](int position) {
            QTextCursor cursor(editor->document());
            cursor.setPosition(position);
            cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
            return cursor.charFormat();
        };
        check(editor->toPlainText() == "Feed the dragon!", "formatting preserves task text");
        check(at(0).fontPointSize() == 28 && at(0).fontWeight() == QFont::Bold && at(0).fontItalic(),
              "selected word keeps size bold and italic");
        check(at(5).fontPointSize() == 16 && at(5).fontWeight() != QFont::Bold && !at(5).fontItalic(),
              "formatting leaves unselected text unchanged");
        check(at(15).fontPointSize() == 22 && at(15).fontWeight() == QFont::Bold && at(15).fontItalic(),
              "formatting without selection applies to newly typed text");
    };
    {
        TodoWindow window;
        window.show();
        window.activateWindow();
        window.findChild<QToolButton *>("compactMode")->setChecked(false);
        auto *list = window.findChild<QListWidget *>("taskList");
        auto *row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(0)));
        auto *size = window.findChild<QSpinBox *>("fontSize");
        QToolButton *bold = nullptr;
        QToolButton *italic = nullptr;
        for (auto *button : window.findChildren<QToolButton *>()) {
            if (button->text() == "B") bold = button;
            if (button->text() == "I") italic = button;
        }
        check(bold && italic, "formatting buttons available");
        QTest::qWait(30);
        row->editor->setFocus();
        QTextCursor cursor(row->editor->document());
        cursor.setPosition(4, QTextCursor::KeepAnchor);
        row->editor->setTextCursor(cursor);
        auto enterSize = [size](const char *value) {
            size->setFocus();
            QTest::keyClick(size, Qt::Key_A, Qt::ControlModifier);
            QTest::keyClicks(size, value);
            QTest::keyClick(size, Qt::Key_Return);
        };
        enterSize("28");
        QTest::mouseClick(size, Qt::LeftButton, Qt::NoModifier, QPoint(size->width() - 16, 10));
        check(size->value() == 29, "upper arrow increases selected text size");
        QTest::mouseClick(size, Qt::LeftButton, Qt::NoModifier, QPoint(size->width() - 16, size->height() - 10));
        check(size->value() == 28, "lower arrow decreases selected text size");
        QTest::mouseClick(bold, Qt::LeftButton);
        QTest::mouseClick(italic, Qt::LeftButton);
        row->editor->setFocus();
        cursor = row->editor->textCursor();
        cursor.movePosition(QTextCursor::End);
        row->editor->setTextCursor(cursor);
        enterSize("22");
        QTest::mouseClick(bold, Qt::LeftButton);
        QTest::mouseClick(italic, Qt::LeftButton);
        QTest::keyClicks(row->editor, "!");
        checkDragonFormatting(row->editor);
        for (int i = 0; i < 12; ++i) {
            window.resize(i % 2 ? 420 : 900, 600);
            QTest::qWait(10);
        }
        QTest::qWait(100);
        QSignalSpy layoutChanges(list->model(), &QAbstractItemModel::dataChanged);
        QTest::qWait(150);
        check(layoutChanges.isEmpty(), "mixed-format row layout settles after resizing");
        checkDragonFormatting(row->editor);
        check(window.close(), "mixed formatting saves successfully");
    }
    {
        TodoWindow window;
        auto *list = window.findChild<QListWidget *>("taskList");
        auto *row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(0)));
        checkDragonFormatting(row->editor);
        window.close();
    }
    write(R"([{"html":"Saved task","done":false}])");
    {
        TodoWindow window;
        window.show();
        auto *list = window.findChild<QListWidget *>("taskList");
        auto *row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(0)));
        const QByteArray saved = read();
        const QString backup = path + ".test-backup";
        // A directory at the destination makes writes fail even when tests run as root.
        check(QFile::rename(path, backup), "preserve fixture before simulating write failure");
        check(QDir().mkdir(path), "make task destination unavailable");
        row->editor->setPlainText("Unsaved dragon task");
        QLabel *error = nullptr;
        for (auto *label : window.findChildren<QLabel *>())
            if (label->text().startsWith("Could not save tasks:")) error = label;
        check(error && !error->isHidden(), "write failure is shown to the user");
        check(!window.close() && window.isVisible(), "failed save prevents closing the window");
        check(row->editor->toPlainText() == "Unsaved dragon task", "failed save keeps edits in memory");
        QFile previous(backup);
        check(previous.open(QIODevice::ReadOnly) && previous.readAll() == saved,
              "previous saved tasks survive failed writes");
        previous.close();
        check(QDir().rmdir(path) && QFile::rename(backup, path), "restore writable destination");
        check(window.close(), "close retries saving after the destination is restored");
        check(error->isHidden(), "successful retry clears the error");
        const auto tasks = QJsonDocument::fromJson(read()).array();
        check(tasks.size() == 1 && tasks.at(0).toObject().value("html").toString().contains("Unsaved dragon task"),
              "retry saves the latest edits");
    }
    {
        TodoWindow window;
        auto *list = window.findChild<QListWidget *>("taskList");
        auto *row = dynamic_cast<TaskRow *>(list->itemWidget(list->item(0)));
        check(row->editor->toPlainText() == "Unsaved dragon task", "saved retry survives restart");
        window.close();
    }
    write("broken JSON");
    {
        TodoWindow window;
        check(!window.findChild<QListWidget *>("taskList")->isEnabled(), "prevent edits after load failure");
        window.close();
    }
    check(read() == "broken JSON", "preserve unreadable file");
    QSettings().sync();
    for (const auto &fixture : {qMakePair(otherPath, otherTasks), qMakePair(otherSettingsPath, otherSettings)}) {
        QFile file(fixture.first);
        check(file.open(QIODevice::ReadOnly) && file.readAll() == fixture.second,
              "editing and changing settings never modifies the other profile");
    }
    qInfo("All regression checks passed");
}
