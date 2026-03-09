//
// Created by Aleksandr on 10.03.2026.
//

#ifndef CLASSPATH_H
#define CLASSPATH_H

#include <stdint.h>
#include <stddef.h>

/**
 * Структура Classpath — объединяет три типа путей:
 * - bootstrap classpath (jre/lib/*)
 * - extension classpath (jre/lib/ext/*)
 * - user classpath (текущая директория или указанная через -cp)
 */
typedef struct Classpath {
    char* bootstrap_path;   // Путь к jre/lib
    char* extension_path;   // Путь к jre/lib/ext
    char* user_path;        // Пользовательский путь (-cp)
} Classpath;

/**
 * Создаёт Classpath на основе аргументов командной строки
 * В книге это делается через парсинг -cp и использование JAVA_HOME
 */
Classpath* classpath_parse(const char* jre_option, const char* cp_option);

/**
 * Ищет class-файл по имени (например, "java/lang/Object")
 * Возвращает массив байт и его размер через out_len
 * Следуя книге, ищем сначала bootstrap, потом extension, потом user
 */
uint8_t* classpath_read_class(Classpath* cp, const char* class_name, size_t* out_len);

/**
 * Освобождает память Classpath
 */
void classpath_free(Classpath* cp);

/**
 * Вспомогательная функция: преобразует имя класса в путь к файлу
 * Например: "java/lang/Object" -> "java/lang/Object.class"
 */
char* classname_to_path(const char* classname);

#endif // CLASSPATH_H