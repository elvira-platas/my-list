# My List

A small task list for KDE Plasma.

![My List with a demo task list: feed the dragon, order fireproof curtains, and other daily chores.](docs/my-list.png)

Desktop screenshot on KDE Plasma with a demo list.

## Build and run

Requires Qt 6 development packages (Widgets and qmake), a C++17 compiler, and Make.

Builds default to **My List Lab**, with its own tasks, settings and a **LAB** badge. It can run alongside the everyday **My List**. Tasks are not synchronized between them.

Both builds use bright fuchsia accents and open at no less than 1149 × 800 pixels, including with an empty list. Larger saved window dimensions are restored.

```sh
mkdir -p build/lab
cd build/lab
qmake6 ../../writer-todo.pro
make -j2
./writer-todo-lab
```

To build the everyday version separately, start from the project root:

```sh
mkdir -p build/stable
cd build/stable
qmake6 ../../writer-todo.pro CONFIG+=stable
make -j2
```

The everyday profile keeps the existing `writer-todo` tasks and settings. Keep its installed executable outside the source folder, and update it separately after testing and backing up its data.

## Use

- **+** adds a task; the checkbox marks it done; **×** deletes it.
- **▶** highlights one task to work on now.
- The **eye** button hides or shows completed tasks.
- The **corner arrows** switch compact mode on or off. KDE window decorations stay available.
- The **gear** opens background and whole-list text settings. The bottom controls format the active task or selected text.
- **Restore task** brings back the latest deleted task during the current session, with no timer.

Drag the dotted handle to reorder tasks. Keyboard shortcuts: `Ctrl+N` adds, `Ctrl+S` saves, and `Ctrl+Shift+Delete` deletes the selected task. Hover tooltips are disabled for head-gaze use.

## Checks

Requires Qt Test. From the project root, check Lab:

```sh
mkdir -p build/tests-lab
cd build/tests-lab
qmake6 ../../tests/regression.pro
make -j2
QT_QPA_PLATFORM=offscreen ./regression
```

Repeat in `build/tests-stable`, adding `CONFIG+=stable` to the qmake command, to check the everyday profile. Checks use temporary task data and settings and verify that changes leave the other profile's files intact.

After building both apps, check simultaneous use, repeat launches and crash recovery from the project root:

```sh
python3 tests/single_instance.py build/lab/writer-todo-lab build/stable/writer-todo
```

## How it was made

The code was generated and revised by OpenAI Codex, an AI coding assistant. Elvira Platas proposed the app, described how it should work, tested it in AR glasses, and requested changes. She did not write the code.

## License

Project source files and bundled SVG icons are provided under the [MIT License](LICENSE).

Qt is a separate dependency with its own [licensing terms](https://doc.qt.io/qt-6/licensing.html); its libraries are not bundled in this repository.
