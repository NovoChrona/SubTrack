# SubTrack

Настольное приложение для учёта подписок и регулярных расходов. Проект лабораторной работы № 2.

Основные функции — регистрация и вход, управление подписками, расчёт среднемесячных и годовых расходов, уведомления о предстоящих платежах.

## Сборка утилиты базы данных

Откройте [CMakeLists.txt](CMakeLists.txt) в Qt Creator, выберите комплект Qt 6 MinGW 64-bit и соберите цель `subtrack_db_init`. При запуске утилита создаёт базу `%LOCALAPPDATA%\SubTrack\subtrack.sqlite` с таблицами `users`, `subscriptions` и `notifications`.

В **Projects → Run → Command line arguments** можно задать отдельный файл для проверки.

```text
--database C:/SubTrack/SubTrack-core/build/subtrack-test.sqlite
```

Чтобы прочитать одну из таблиц, добавьте `--table users`, `--table subscriptions` или `--table notifications`. Результат появится в **Application Output**. Утилита открывает таблицы только для чтения и выводит из `users` идентификаторы и логины.
