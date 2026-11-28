#include "http_server_header.h"
#include <strings.h>
#include <string.h>
#include "sqlite3.h"
#include <time.h>
#include <stdlib.h>


/**
 * @brief Function for testing db connection
 * 
 * Function tests if database is available. Checks if all tables are in place.
 * 
 * @return 0 if connection is successful, 
 * 
 */
int test_con(char* db_path) {
    
    sqlite3 *db;
    if(sqlite3_open(db_path, &db) != 0) {
        //jeśli nie ma bazy danych
        return -1;
    }

    

    return 0;
}




/**
 * @brief Function for accquiring info aboute file from data base
 * 
 * Function(WILL BE) using connector to receive data from data base. It will
 * connect file to its zone, then return required information.
 * 
 * @param filename Name of the file in data base.
 * 
 * @param page_info Struct to be updated by the function.
 * 
 * @return 0 if file was found, -1 if no db found, -2 if prepare failed,
 * -3 if bind failed, -4 if no file found.
 */
int get_file_info(char* db_path, char *filename, struct file_info_struct* file_info) {

    sqlite3 *db;
    if(sqlite3_open(db_path, &db) != 0) {
        //jeśli nie ma bazy danych
        return -1;
    }

    sqlite3_stmt *stmt; //statement sqlite3

    //char select_statement[250];

    //snprintf(select_statement, 250, "SELECT Files.file_path, Files.zone_id, Zones.zone_name, Zones.zone_type FROM Files INNER JOIN Zones ON Zones.zone_id = Files.zone_id WHERE file_name = \"%s\";", filename);

    char select_statement[] = "SELECT Files.file_path, Files.zone_id, Zones.zone_name, Zones.zone_type FROM Files INNER JOIN Zones ON Zones.zone_id = Files.zone_id WHERE file_name = ?;";

    if(sqlite3_prepare_v2(db, select_statement, -1, &stmt, NULL) != 0) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -2;
    }

    if(sqlite3_bind_text(stmt, 1, filename, -1, SQLITE_TRANSIENT) != SQLITE_OK) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -3;
    }

    if(sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -4;
    }

    const char *file_path = sqlite3_column_text(stmt, 0);
    const char *zone_name = sqlite3_column_text(stmt, 2);
    const int zone_id = sqlite3_column_int(stmt, 1);
    const int zone_type = sqlite3_column_int(stmt, 3);

    strcpy(file_info->file_path, (char *)file_path);
    strcpy(file_info->zone_name, (char *)zone_name);
    memcpy(&(file_info->zone_id), &zone_id, sizeof(int));
    memcpy(&(file_info->zone_type), &zone_type, sizeof(int));
    

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return 0;
}





/**
 * @brief Simple function for authentication
 * 
 * Function establishes connection to database. Finds user with given login, compares passwords and returns integer depending on the outcome.
 * 
 * @param login pointer to char list with login
 * 
 * @param password pointer to char list with password
 * 
 * @param user_id pointer to int where id of user with given credential is stored
 * 
 * @return 0 if authentication correct, 
 * -1 if no database found, -2 if prepare failed, 
 * -3 if bind failed, -4 if no user found, 
 * -5 if execution failed, -6 if password incorrect, -7 for timeout error.
 */
int authenticate(char* db_path, char* login, char* password, int* user_id) {
    sqlite3 *db;
    if(sqlite3_open(db_path, &db) != 0) {
        //jeśli nie ma bazy danych
        return -1;
    }

    if(sqlite3_busy_timeout(db, 500) != SQLITE_OK) {
        sqlite3_close(db);
        return -7;
    }

    sqlite3_stmt *stmt; //statement sqlite3

    //char select_statement[100];

    //snprintf(select_statement, 100, "SELECT user_id, password FROM Users WHERE username = \"%s\";", login);
    char select_statement[] = "SELECT user_id, password FROM Users WHERE username = ?;";

    if(sqlite3_prepare_v2(db, select_statement, -1, &stmt, NULL) != 0) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -2;
    }

    if(sqlite3_bind_text(stmt, 1, login, -1, SQLITE_TRANSIENT) != SQLITE_OK) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -3;
    }


    int sqlite_step = sqlite3_step(stmt);
    if(sqlite_step == SQLITE_DONE) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -4;
    }
    else if(sqlite_step != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -5;
    }
    

    const unsigned char* selected_password = (const unsigned char*)sqlite3_column_text(stmt, 1);
    

    if(strcasecmp(password, selected_password) != 0) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -6;
    }
    
    //po zalogowaniu zapamiętujemy user_id
    //korzystamy z user_id zamiast username bo jest kluczem głównym i jest łatwiejszy w zapisaniu
    *user_id = sqlite3_column_int(stmt, 0);

    //nie można finalizować stmt przed sprawdzeniem hasła bo wtedy zmienia się też selected_password
    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return 0;
}

/**
 * @brief Function for saving new session id in db
 * 
 * Function saves generated token with corresponding username
 * 
 * @param token pointer to char list representing session id
 * 
 * @param user_id integer carrying user_id
 * 
 * @param expiry int representing time when token expires
 * 
 * @return 0 if execution successful, -1 if database could not be opened, -2 if prepare failed,
 * -3 if bind failed, -4 if execution failed, -5 if timeout failed.
 */
int save_session_id(char* db_path, char* session_id, int user_id, time_t expiry) {
    sqlite3* db;
    if(sqlite3_open(db_path, &db) != 0) {
        //jeśli nie ma bazy danych
        return -1;
    }

    if(sqlite3_busy_timeout(db, 500) != SQLITE_OK) {
        sqlite3_close(db);
        return -5;
    }


    //char insert_statement[200];
    //snprintf(insert_statement, 200, "INSERT INTO Sessions (session_id, user_id, expiry) VALUES(\"%s\", \"%d\", %ld);", session_id, user_id, expiry);

    char insert_statement[] = "INSERT INTO Sessions (session_id, user_id, expiry) VALUES(?, ?, ?);";

    sqlite3_stmt* stmt;

    if(sqlite3_prepare_v2(db, insert_statement, -1, &stmt, NULL) != SQLITE_OK) {
        return -2;
    }


    //if(sqlite3_exec(db, insert_statement, NULL, NULL, NULL) != 0) {
    //
    //    sqlite3_close(db);
    //    return -2;
    //}

    if(sqlite3_bind_text(stmt, 1, session_id, -1, SQLITE_TRANSIENT) != SQLITE_OK || sqlite3_bind_int(stmt, 2, user_id) != SQLITE_OK || sqlite3_bind_int64(stmt, 3, (sqlite3_int64)expiry) != SQLITE_OK ) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -3;
    }

    if(sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -4;
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return 0;
}

/**
 * @brief Authorizing function
 * 
 * 
 * 
 * @param session_id pointer to char list containing sesion_id
 * 
 * @param client_info client info struct for retrieving username and his permissions
 * 
 * @return 0 if authorization successful, -1 if database could not be opened,
 * -2 if select query execution failed, -3 if bind failed.
 * -4 if givent session_id not found, -5 if token expired.
 * 
 */
int authorize(char* db_path, char* session_id, struct client_info_struct* client_info) {
    sqlite3* db;
    if(sqlite3_open(db_path, &db) != 0) {
        return -1;
    }

    sqlite3_stmt* stmt;

    //char select_statement[250];

    //snprintf(select_statement, 250, "SELECT Users.username, Sessions.expiry, Users.elevated FROM Sessions INNER JOIN Users ON Sessions.user_id = Users.user_id WHERE session_id=\"%s\";", session_id);

    char select_statement[] = "SELECT Users.username, Sessions.expiry, Users.elevated FROM Sessions INNER JOIN Users ON Sessions.user_id = Users.user_id WHERE session_id=?;";
    char status = sqlite3_prepare_v2(db, select_statement, -1, &stmt, NULL);
    if(status != 0) {
        sqlite3_close(db);
        return -2;
    }

    if(sqlite3_bind_text(stmt, 1, session_id, -1, SQLITE_TRANSIENT) != SQLITE_OK) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -3;
    }

    if(sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -4;
    }

    //sprawdzanie czy token nie jest expired
    int expiry = sqlite3_column_int(stmt, 1);

    if(time(NULL) > expiry) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -5;
    }



    //zapisanie info o uzytkowniku
    const char* name = sqlite3_column_text(stmt, 0);


    strcpy(client_info->name, (char *)name);

    client_info->elevated = sqlite3_column_int(stmt, 2);

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    
    return 0;
}

/**
 * @brief Authorizing function with NAS info retrieving
 * 
 * @param session_id pointer to null-terminated string with session_id
 * 
 * @param client_info pointer to client_info_struct where user info from db will be stored
 * 
 * @return 0 if execution successful, -1 if db could not be opened, -2 if select query execution failed,
 * -3 if bind failed, -4 if session_id not found in db, -5 if token is expired.
 * Function returns 1 if user authorized successfuly, but no NAS login info was found.
 */
int authorize_NAS(char* db_path, char* session_id, struct client_info_struct* client_info) {
    sqlite3* db;
    if(sqlite3_open(DB_PATH, &db) != 0) {
        return -1;
    }

    sqlite3_stmt* stmt;


    char select_statement[] = "SELECT Users.username, Users.elevated, Sessions.expiry, NAS_Users.NAS_username, NAS_Users.NAS_password FROM Users INNER JOIN Sessions ON Users.user_id = Sessions.user_id LEFT JOIN NAS_Users ON Users.user_id = NAS_Users.user_id WHERE session_id=?;";
    

    if(sqlite3_prepare_v2(db, select_statement, -1, &stmt, NULL) != 0) {
        sqlite3_close(db);
        return -2;
    }

    if(sqlite3_bind_text(stmt, 1, session_id, -1, SQLITE_TRANSIENT) != SQLITE_OK) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -3;
    }

    if(sqlite3_step(stmt) != SQLITE_ROW) {
        printf("TEST, ROW error.\n");
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -4;
    }

    //sprawdzanie czy token nie jest expired
    int expiry = sqlite3_column_int(stmt, 2);
    if(time(NULL) > expiry) {
        printf("TEST, expired entered.\n");
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return -5;
    }   




    //zapisanie info o uzytkowniku
    const char* name = sqlite3_column_text(stmt, 0);
    strcpy(client_info->name, (char *)name);

    //zapisane info o credentialach NAS
    const char* NAS_username = sqlite3_column_text(stmt, 3);
    const char* NAS_password = sqlite3_column_text(stmt, 4);


    

    client_info->elevated = sqlite3_column_int(stmt, 1);

    //po zapisaniu info o użytkowniku, bo to zawsze chcemy, sprawdzamy czy istnieje NAS

    if(NAS_password == NULL || NAS_username == NULL) {
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return 1;
    }


    strcpy(client_info->NAS_username, (char*)NAS_username);
    strcpy(client_info->NAS_password, (char*)NAS_password);

    sqlite3_finalize(stmt);
    sqlite3_close(db);

    return 0;
}



/**
 * @brief function for dropping all sessions stored
 * 
 * Function connects to database and drops all records from "Sessions". 
 * Usecase - closing the server
 * 
 * @return 0 if execution successful, -1 if database could not be opened, -2 if statement execution unsuccessful.
 * 
 */
int drop_all_sessions(char* db_path) {
    sqlite3* db;
    if(sqlite3_open(db_path, &db) != 0) {
        return -1;
    }

    sqlite3_exec(db, "DELETE FROM Sessions;", NULL, NULL, NULL);
    sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL);
    
    sqlite3_close(db);
    return 0;

}


/**
 * @brief Function for dropping specific session
 * 
 * Function drops session selected by session_id from database.
 * 
 * @param session_id char pointer to null-terminated string containing session id
 * 
 * @return 0 if execution succesful, -1 if database could not be opened, -2 if statement execution unsuccessful, -3 if no row deleted, -4 if more then one row deleted.
 */
int drop_session(char* db_path, char* sesion_id) {
    sqlite3* db;
    if(sqlite3_open(db_path, &db) != 0) {
        return -1;
    }

    char statement[300];
    snprintf(statement, 300, "DELETE FROM Sessions WHERE session_id = \"%s\";", sesion_id);

    if(sqlite3_exec(db, statement, NULL, NULL, NULL) != SQLITE_OK) {
        sqlite3_close(db);
        return -2;
    };
    int changes = sqlite3_changes(db);
    if(changes == 0) {
        sqlite3_close(db);
        return -3;
    }
    else if(changes > 1) {
        sqlite3_close(db);
        return -4;
    }
    sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL);

    sqlite3_close(db);
    return 0;
}


//ORGANIZACJA BAZY PLIKÓW

//TABELA Z PLIKAMI
//W tabeli musi być:
//id
//nazwa(na ten moment to co się podaje tutaj test.html)
//codename(można odpuścić ale można dodać dla ułatwienia)
//ścieżka jeśli chcemy podzielić strony na foldery
//id strefy do której należy plik

//TABELA ZE STREFAMI
//Musi w niej być
//id
//nazwa(pewnie odnosząca się do strony)
//typ(0 - dostęp wolny, 1 - administracja, 2 - personalne)
//(czy lepiej przypisać dostęp użytkownik do strefy czy strefa do użytkownika?)(chyba lepiej strefa do użytkownika)

//Strefy:
//Global - na skrypty dostępne z każdej podstrony
//Main - strona główna
//Test - strona do testów 
//  id 100
//  type 0  

//ostatecznie oddać chcemy ścieżkę do pliku, typ, nazwę i id strefy do której należy