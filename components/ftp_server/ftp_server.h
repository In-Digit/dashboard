#ifndef FTP_SERVER_H
#define FTP_SERVER_H
#define FTP_PORT         21
#define DATA_BUF_SIZE    2048
#define MAX_PATH_LEN     256
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Запустить FTP-сервер на порту 21 (без пароля).
 *        Сервер работает в отдельной задаче на ядре 1.
 *        Если сервер уже был запущен, предыдущая задача останавливается.
 */
void ftp_server_start(void);

/**
 * @brief Остановить FTP-сервер (уведомляет задачу, ожидает завершения).
 */
void ftp_server_stop(void);

#ifdef __cplusplus
}
#endif
#endif