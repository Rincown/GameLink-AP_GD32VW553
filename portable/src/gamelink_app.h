/**
 * @file gamelink_app.h
 * @brief GameLink AP - Public API
 */
#ifndef GAMELINK_APP_H
#define GAMELINK_APP_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Initialize and start the GameLink AP.
 * Call this once after your RTOS scheduler has started.
 * This function blocks forever (runs CLI loop).
 */
void gamelink_start(void);

/**
 * Feed a character to the CLI from UART RX.
 * Call this from your UART interrupt handler.
 */
void gamelink_cli_feed(char c);

#ifdef __cplusplus
}
#endif
#endif /* GAMELINK_APP_H */
