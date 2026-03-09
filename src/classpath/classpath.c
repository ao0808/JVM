//
// Created by Aleksandr on 10.03.2026.
//

#include "classpath.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>

#ifdef _WIN32
    #define PATH_SEPARATOR ';'
    #define DIR_SEPARATOR '\\'
#else
    #define PATH_SEPARATOR ':'
    #define DIR_SEPARATOR '/'
#endif

/**
 * Ищем JRE через JAVA_HOME или относительно исполняемого файла
 * В реализации на C нужно получить переменную окружения JAVA_HOME
 */
static char* find_jre_dir() {
    char* java_home = getenv("JAVA_HOME");
    if (java_home == NULL) {
        fprintf(stderr, "Warning: JAVA_HOME not set, trying current directory\n");
        return strdup(".");
    }

    // Формируем путь к jre: $JAVA_HOME/jre
    char* jre_path = malloc(strlen(java_home) + 5);
    sprintf(jre_path, "%s/jre", java_home);

    // Проверяем, существует ли директория
    struct stat st;
    if (stat(jre_path, &st) == 0 && S_ISDIR(st.st_mode)) {
        return jre_path;
    }

    // Если jre нет, может быть это современный JDK без отдельной jre
    free(jre_path);
    return strdup(java_home);
}

/**
 * Создаёт запись для директории (DirEntry в книге)
 */
Classpath* classpath_parse(const char* jre_option, const char* cp_option) {
    Classpath* cp = calloc(1, sizeof(Classpath));

    // 1. Определяем JRE путь
    char* jre_dir = find_jre_dir();

    // Bootstrap path: jre/lib/*
    cp->bootstrap_path = malloc(strlen(jre_dir) + 10);
    sprintf(cp->bootstrap_path, "%s/lib", jre_dir);

    // Extension path: jre/lib/ext/*
    cp->extension_path = malloc(strlen(jre_dir) + 15);
    sprintf(cp->extension_path, "%s/lib/ext", jre_dir);

    free(jre_dir);

    // 2. User path: из -cp или текущая директория
    if (cp_option != NULL && strlen(cp_option) > 0) {
        cp->user_path = strdup(cp_option);
    } else {
        cp->user_path = strdup(".");
    }

    printf("[Classpath] Bootstrap: %s\n", cp->bootstrap_path);
    printf("[Classpath] Extension: %s\n", cp->extension_path);
    printf("[Classpath] User: %s\n", cp->user_path);

    return cp;
}

/**
 * Преобразует имя класса в путь к файлу
 * Например: "java/lang/Object" -> "java/lang/Object.class"
 */
char* classname_to_path(const char* classname) {
    // Добавляем .class в конец
    char* path = malloc(strlen(classname) + 7);
    sprintf(path, "%s.class", classname);
    return path;
}

/**
 * Читает файл полностью, возвращает указатель на байты
 */
static uint8_t* read_file(const char* full_path, size_t* out_len) {
    FILE* file = fopen(full_path, "rb");
    if (!file) return NULL;

    // Определяем размер файла
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (size <= 0) {
        fclose(file);
        return NULL;
    }

    // Читаем всё содержимое
    uint8_t* data = malloc(size);
    if (!data) {
        fclose(file);
        return NULL;
    }

    size_t read = fread(data, 1, size, file);
    fclose(file);

    if (read != size) {
        free(data);
        return NULL;
    }

    *out_len = size;
    return data;
}

/**
 * Ищет файл в конкретной директории (рекурсивно или нет)
 * По книге: поддержка jar/zip файлов (тут пока только директории)
 */
static uint8_t* try_read_from_dir(const char* base_dir, const char* class_path, size_t* out_len) {
    // Формируем полный путь: base_dir/class_path
    char* full_path = malloc(strlen(base_dir) + strlen(class_path) + 2);
    sprintf(full_path, "%s/%s", base_dir, class_path);

    uint8_t* data = read_file(full_path, out_len);
    free(full_path);
    return data;
}

/**
 * Основная функция поиска класса
 * Реализует трёхуровневый поиск:
 * 1. Bootstrap (jre/lib)
 * 2. Extension (jre/lib/ext)
 * 3. User (текущая директория или -cp)
 */
uint8_t* classpath_read_class(Classpath* cp, const char* class_name, size_t* out_len) {
    // Преобразуем имя класса в путь
    char* class_path = classname_to_path(class_name);
    uint8_t* data = NULL;

    // 1. Пробуем bootstrap
    data = try_read_from_dir(cp->bootstrap_path, class_path, out_len);
    if (data) {
        printf("[Classpath] Found in bootstrap: %s/%s\n", cp->bootstrap_path, class_path);
        free(class_path);
        return data;
    }

    // 2. Пробуем extension
    data = try_read_from_dir(cp->extension_path, class_path, out_len);
    if (data) {
        printf("[Classpath] Found in extension: %s/%s\n", cp->extension_path, class_path);
        free(class_path);
        return data;
    }

    // 3. Пробуем user path (может содержать несколько путей через разделитель)
    // По книге: нужно поддерживать несколько путей (CompositeEntry)
    char* user_path_copy = strdup(cp->user_path);
    char* saveptr;
    char* path = strtok_r(user_path_copy, &(char){PATH_SEPARATOR}, &saveptr);

    while (path != NULL) {
        data = try_read_from_dir(path, class_path, out_len);
        if (data) {
            printf("[Classpath] Found in user path: %s/%s\n", path, class_path);
            break;
        }
        path = strtok_r(NULL, &(char){PATH_SEPARATOR}, &saveptr);
    }

    free(user_path_copy);
    free(class_path);

    if (!data) {
        printf("[Classpath] Class not found: %s\n", class_name);
    }

    return data;
}

void classpath_free(Classpath* cp) {
    if (!cp) return;
    free(cp->bootstrap_path);
    free(cp->extension_path);
    free(cp->user_path);
    free(cp);
}