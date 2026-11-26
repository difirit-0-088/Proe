#pragma once
#include <string>

int OpenDB();
int createTable();
int checkAuth(const std::string& username, const std::string& password, std::string& response);
void CloseDB();