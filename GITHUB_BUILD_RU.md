# Сборка RESONANCE KILLER в облаке GitHub Actions

1. Создай на GitHub **Private** repository с именем `resonance-killer`.
2. На странице репозитория нажми **Add file → Upload files**.
3. Распакуй архив проекта и перетащи ВСЁ содержимое папки `ResonanceKiller` в окно загрузки GitHub. Важно: вместе с исходниками должна загрузиться скрытая папка `.github` с файлом `.github/workflows/build-windows.yml`.
4. Нажми **Commit changes** (оставь ветку `main`).
5. Открой вкладку **Actions**. Если GitHub попросит разрешить workflows, подтверди.
6. Выбери workflow **Build RESONANCE KILLER (Windows VST3)** слева и нажми **Run workflow → Run workflow**.
7. Дождись окончания. Зелёная галочка означает, что задача завершилась успешно. Красный крест — сборка не прошла; тогда нужен лог ошибки.
8. Открой завершённый запуск workflow, внизу страницы найди **Artifacts** и скачай `RESONANCE_KILLER_Windows_VST3`.
9. Распакуй скачанный ZIP. Внутри будет папка `RESONANCE KILLER.vst3`. Её можно скопировать в `C:\Program Files\Common Files\VST3`, затем в FL Studio открыть **Options → Manage plugins → Find installed plugins**.

GitHub Actions выполняет сборку на удалённой Windows-машине. На локальном компьютере не нужно запускать CMake, Git или Visual Studio для компиляции. При первой сборке CMake скачает JUCE из официального репозитория JUCE.

Важно: это исходный экспериментальный плагин. Успешная компиляция не означает, что алгоритм уже прошёл полноценное аудиотестирование. Не используй его на важных проектах без проверки на копии сессии.
