# Лабораторная работа № 1. Создание примитивного модуля ядра

Данный модуль ядра при загрузке пишет в лог ядра `Hello World!`, а при выгрузке — `Cleaning...`. Модуль написан для отработки сборки, загрузки модулей ядра и подписи для обхода ограничения Secure Boot (MOK).

Проект собирается под версию ядра `7.0.0-56-generic` системы `Ubuntu linux`.

## Структура проекта

- `HelloWorld.c` — исходный код модуля
- `Makefile` — файл сборки проекта
- `MOK.priv` — приватный ключ MOK
- `MOK.der` — сертификат MOK
- `HelloWorld.ko` — собранный и подписанный модуль
- `Pasted image.png` — скриншот работы модуля

## Внесённые изменения

1. Модуль оформлен по канону: `MODULE_LICENSE("GPL")`, `MODULE_AUTHOR`, `MODULE_DESCRIPTION`.
2. Точки входа объявлены через `module_init(hello_init)` / `module_exit(hello_cleanup)`.
3. Вывод в лог ядра выполняется через `printk(KERN_INFO ...)`.
4. Сгенерированы ключ и сертификат MOK (`MOK.priv`, `MOK.der`), сертификат импортирован в прошивку через `mokutil` и MOK Manager.
5. Модуль подписан ключом MOK (`sign-file`) для загрузки при включённом Secure Boot.

## Подпись и обход Secure Boot

```bash
# 1. Сгенерировать ключ и сертификат MOK
openssl req -new -x509 -newkey rsa:2048 -keyout MOK.priv \
    -outform DER -out MOK.der -nodes -days 36500 \
    -subj "/CN=KairiSO Module Key/"

# 2. Импортировать сертификат в MOK (запросит пароль)
sudo mokutil --import MOK.der

# 3. Перезагрузиться, в MOK Manager выбрать Enroll MOK,
#    ввести пароль из шага 2, перезагрузиться.

# 4. Подписать модуль
sudo /lib/modules/$(uname -r)/build/scripts/sign-file \
    sha256 MOK.priv MOK.der HelloWorld.ko

# Проверить подпись
modinfo HelloWorld.ko | grep -E "signer|sig_key"
```

## Сборка и установка

### Сборка

Сборка проекта осуществляется посредством Makefile.

Для сборки проекта применяется команда:
```bash
make
```

### Установка модуля

Для установки модуля используется команда:
```bash
sudo insmod HelloWorld.ko
```
- Для выполнения команды необходимы права администратора

Проверить установку модуля можно при помощи команды:
```bash
lsmod | grep HelloWorld
```

После установки модуля можно увидеть сообщение, которое он вывел, при помощи команды:
```bash
sudo dmesg | tail -5
```
Вывод:
```
Hello World!
```

### Удаление модуля

Для удаления установленного модуля воспользуемся командой:
```bash
sudo rmmod HelloWorld
```

После удаления в логе можно увидеть сообщение об удалении модуля:
```bash
sudo dmesg | tail -5
```
Вывод:
```
Cleaning...
```

![Работа модуля](Pasted%20image.png)
