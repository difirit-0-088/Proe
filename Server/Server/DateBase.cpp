#include "DateBase.h"
#include <sqlite3.h>
#include <iostream>
#include <functional>

sqlite3* db = nullptr;

// задание 1: Хеширование пароля
// Функция принимает обычный пароль и возвращает его хеш
std::string hashPassword(const std::string& password) {
    std::hash<std::string> hasher;
    size_t hashValue = hasher(password);
    return std::to_string(hashValue);
}

int OpenDB() {
    int result = sqlite3_open("Rur.db", &db);
    if (result != SQLITE_OK) {
        std::cerr << "Ошибка открытия БД: " << sqlite3_errmsg(db) << std::endl;
    }
    return result;
}

int createTable() {
    std::string sql = "CREATE TABLE IF NOT EXISTS USERS("
        "ID INTEGER PRIMARY KEY AUTOINCREMENT, "
        "LOGIN TEXT NOT NULL,"
        "PASSWORD TEXT NOT NULL);";

    int result = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr);
    if (result != SQLITE_OK) {
        std::cerr << "Ошибка создания таблицы: " << sqlite3_errmsg(db) << std::endl;
    }
    return result;
}

int checkAuth(const std::string& username, const std::string& password, std::string& response) {
    std::string sql = "SELECT PASSWORD FROM USERS WHERE LOGIN = ?;";
    sqlite3_stmt* stmt;

    int result = sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr);
    if (result != SQLITE_OK) {
        response = "Internal server error";
        return result;
    }

    sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
    result = sqlite3_step(stmt);

    if (result == SQLITE_ROW) {
        // Пользователь найден
        const unsigned char* storePasswordHash = sqlite3_column_text(stmt, 0);
        std::string dbHash = reinterpret_cast<const char*>(storePasswordHash);

        // Хешируем введенный пароль и сравниваем его с хешем из базы данных
        if (dbHash == hashPassword(password)) {
            response = "You login account";
        }
        else {
            response = "WRONG_PASSWORD";
        }
        sqlite3_finalize(stmt);
    }
    else {
        // Пользователь не найден - регистрация
        sqlite3_finalize(stmt);
        std::string sqlInsert = "INSERT INTO USERS(LOGIN, PASSWORD) VALUES(?,?);";
        result = sqlite3_prepare_v2(db, sqlInsert.c_str(), -1, &stmt, nullptr);

        if (result == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);

            // Сохраняем в базу данных хэш
            std::string hashedPass = hashPassword(password);
            sqlite3_bind_text(stmt, 2, hashedPass.c_str(), -1, SQLITE_TRANSIENT);

            result = sqlite3_step(stmt);
        }
        response = "Registration successful. You login";
        sqlite3_finalize(stmt);
    }
    return 0;
}

void CloseDB() {
    if (db) {
        sqlite3_close(db);
        db = nullptr;
    }
}