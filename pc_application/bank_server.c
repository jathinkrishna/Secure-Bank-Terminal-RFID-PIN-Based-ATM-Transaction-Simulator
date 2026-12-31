

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include "uart.h"

#define MAX_USERS   10
#define MSG_BUF_LEN 64
#define BAUD_RATE   9600   

typedef struct {
    char  tag_id[20];
    char  pin[10];
    char  name[50];
    float balance;
    char status[10];
    int failed_attempts;
} User;

typedef struct Transaction {
    char  tag_id[20];
    char  type[10];
    float amount;
    char  timestamp[25];
    struct Transaction *next;
} Transaction;

static User users[MAX_USERS];
static int  user_count = 0;
static char logged_in_tag[20] = "";   

/* ---- Load users.txt into memory (same format as Step 1) ---- */
static int load_users(void)
{
    FILE *fp = fopen("users.txt", "r");
    if (fp == NULL) {
        printf("Warning: users.txt not found, starting with 0 users\n");
        return 0;
    }

    int count = 0;
    char line[256];

    while (count < MAX_USERS && fgets(line, sizeof line, fp) != NULL) {
        int fields_read = sscanf(line, "%19[^|]|%9[^|]|%49[^|]|%f|%9[^|]|%d",
                            users[count].tag_id, users[count].pin,
                            users[count].name, &users[count].balance,
                            users[count].status, &users[count].failed_attempts);
        if (fields_read >= 4) {
            if (fields_read < 5) strcpy(users[count].status, "ACTIVE");
            if (fields_read < 6) users[count].failed_attempts = 0;
            count++;
        }
    }
    fclose(fp);
    return count;
}

/* ---- Persist all users back to users.txt ---- */
static void save_users(void)
{
    FILE *fp = fopen("users.txt", "w");
    if (fp == NULL) {
        printf("Error: could not save users.txt\n");
        return;
    }
    for (int i = 0; i < user_count; i++) {
        fprintf(fp, "%s|%s|%s|%.2f|%s|%d\n",
                users[i].tag_id, users[i].pin, users[i].name,
                users[i].balance, users[i].status, users[i].failed_attempts);
    }
    fclose(fp);
}

/* ---- Append one line to transactions.txt ---- */
static void log_transaction(const char *tag_id, const char *type, float amount)
{
    FILE *fp = fopen("transactions.txt", "a");
    if (fp == NULL) return;
    fprintf(fp, "%s|%s|%.2f\n", tag_id, type, amount);
    fclose(fp);
}

/* Search the loaded accounts using the RFID tag. */
static User* find_user(const char *tag_id)
{
    for (int i = 0; i < user_count; i++) {
        if (strcmp(users[i].tag_id, tag_id) == 0)
            return &users[i];
    }
    return NULL;
}


/* Collect the latest three transactions for the authenticated card. */
static void send_mini_statement(int fd, char *reply, size_t reply_size)
{
    struct MiniTxn {
        char type[10];
        float amount;
    } recent[3];

    int count = 0;
    FILE *fp;
    char tag[20];
    char type[10];
    float amount;
    int i;

    if (logged_in_tag[0] == '\0' || find_user(logged_in_tag) == NULL) {
        snprintf(reply, reply_size, "@ERR#NO_USER$");
        serialPutString(fd, reply);
        printf("TX: %s\n", reply);
        return;
    }

    fp = fopen("transactions.txt", "r");
    if (fp == NULL) {
        snprintf(reply, reply_size, "@OK\nNo transactions$");
        serialPutString(fd, reply);
        printf("TX: %s\n", reply);
        return;
    }

    while (fscanf(fp, "%19[^|]|%9[^|]|%f", tag, type, &amount) == 3) {
        int ch;

        /* Consume the rest of this line before reading the next record. */
        while ((ch = fgetc(fp)) != '\n' && ch != EOF) {
            
        }

        if (strcmp(tag, logged_in_tag) != 0)
            continue;

        if (count < 3) {
            strncpy(recent[count].type, type, sizeof(recent[count].type) - 1);
            recent[count].type[sizeof(recent[count].type) - 1] = '\0';
            recent[count].amount = amount;
            count++;
        } else {
            recent[0] = recent[1];
            recent[1] = recent[2];
            strncpy(recent[2].type, type, sizeof(recent[2].type) - 1);
            recent[2].type[sizeof(recent[2].type) - 1] = '\0';
            recent[2].amount = amount;
        }
    }

    fclose(fp);

    /* The MCU expects a '$' terminator. Keep each LCD line short. */
    strcpy(reply, "@OK");

    if (count == 0) {
        strncat(reply, "\nNo transactions", reply_size - strlen(reply) - 1);
    } else {
        /* Most recent transaction first. Use short labels to fit 16x2 LCD. */
        for (i = count - 1; i >= 0; i--) {
            char line[24];

            if (strcmp(recent[i].type, "Deposit") == 0)
                snprintf(line, sizeof line, "\nDep:%.2f", recent[i].amount);
            else if (strcmp(recent[i].type, "Withdraw") == 0)
                snprintf(line, sizeof line, "\nWdr:%.2f", recent[i].amount);
            else
                snprintf(line, sizeof line, "\n%.7s:%.2f",
                         recent[i].type, recent[i].amount);

            /* Reserve one byte for '$' and one for '\0'. */
            if (strlen(reply) + strlen(line) + 2 >= reply_size)
                break;

            strcat(reply, line);
        }
    }

    if (strlen(reply) + 2 <= reply_size) {
        strcat(reply, "$");
    } else {
        /* Defensive fallback: a compact response that always fits. */
        snprintf(reply, reply_size, "@ERR#STATEMENT_TOO_LONG$");
    }

    printf("TX mini statement: %s\n", reply);
    serialPutString(fd, reply);
}

/* ---- Handle one incoming message, send the reply ---- */
static void handle_message(int fd, const char *msg)
{
    char reply[MSG_BUF_LEN];
    char tag[20], pin[10];
    char new_pin[5];
    float amount;

    /* PIN change request sent after the MCU confirms the new PIN twice:
       #PIN:CHANGE#NEW:1234#CARD:xxxxxxxx */
    if (sscanf(msg, "#PIN:CHANGE#NEW:%4[0-9]#CARD:%19[^$]", new_pin, tag) == 2 &&
        strlen(new_pin) == 4) {
        User *account = find_user(tag);

        /* Only allow the card authenticated in this session to change its PIN. */
        if (account != NULL && logged_in_tag[0] != '\0' &&
            strcmp(logged_in_tag, tag) == 0) {
            strcpy(account->pin, new_pin);
            save_users();
            snprintf(reply, sizeof reply, "@OK#PIN_CHANGED$");
        } else {
            snprintf(reply, sizeof reply, "@ERR#PIN_CHANGE_DENIED$");
        }
    }
    /* Mini statement: return latest 3 transactions for logged-in card. */
    else if (strncmp(msg, "#TXN:MINISTAT#REQ", 17) == 0) {
        send_mini_statement(fd, reply, sizeof reply);
        return; /* helper sends its own response */
    }
    /* #CARD:xxxxxxxx#PIN:nnnn  (check this BEFORE the plain card check,
       since a card+pin message also starts with "#CARD:") */
    else if (sscanf(msg, "#CARD:%19[^#]#PIN:%9[^$]", tag, pin) == 2) {
        User *account = find_user(tag);
        if (account == NULL) {
            snprintf(reply, sizeof reply, "@ERR#INVALID_CARD$");
        } else if (strcmp(account->status, "BLOCKED") == 0) {
            snprintf(reply, sizeof reply, "@ERR#USER_BLOCKED$");
        } else if (strcmp(account->pin, pin) == 0) {
            account->failed_attempts = 0;
            strcpy(account->status, "ACTIVE");
            strcpy(logged_in_tag, tag);
            save_users();
            snprintf(reply, sizeof reply, "@OK#LOGIN_SUCCESS$");
        } else {
            /* Block the account after three incorrect PIN attempts. */
            account->failed_attempts++;
            if (account->failed_attempts >= 3) {
                strcpy(account->status, "BLOCKED");
                save_users();
                logged_in_tag[0] = '\0';
                snprintf(reply, sizeof reply, "@ERR#USER_BLOCKED$");
            } else {
                save_users();
                snprintf(reply, sizeof reply, "@ERR#INVALID_PIN$");
            }
        }
    }
    /* #CARD:xxxxxxxx  (card tap, no PIN yet) */
    else if (sscanf(msg, "#CARD:%19[^$]", tag) == 1) {
        User *account = find_user(tag);
        if (account == NULL)
            snprintf(reply, sizeof reply, "@ERR#INVALID_CARD$");
        else if (strcmp(account->status, "BLOCKED") == 0)
            snprintf(reply, sizeof reply, "@ERR#USER_BLOCKED$");
        else
            snprintf(reply, sizeof reply, "@OK#VALID_CARD$");
    }
    /* #TXN:BALANCE#REQ */
    else if (strncmp(msg, "#TXN:BALANCE#REQ", 16) == 0) {
        User *account = find_user(logged_in_tag);
        if (account != NULL)
            snprintf(reply, sizeof reply, "@OK#BALANCE:%.2f$", account->balance);
        else
            snprintf(reply, sizeof reply, "@ERR#NO_USER$");
    }
    /* #TXN:DEPOSIT#AMOUNT:1000 */
    else if (sscanf(msg, "#TXN:DEPOSIT#AMOUNT:%f", &amount) == 1) {
        User *account = find_user(logged_in_tag);
        if (account == NULL) {
            snprintf(reply, sizeof reply, "@ERR#NO_USER$");
        } else if (amount <= 0.0f || amount != (float)((int)amount) ||
                   ((int)amount % 100) != 0) {
            snprintf(reply, sizeof reply, "@ERR#INVALID_AMOUNT$");
        } else {
            account->balance += amount;
            save_users();
            log_transaction(account->tag_id, "Deposit", amount);
            snprintf(reply, sizeof reply, "@OK#BALANCE:%.2f$", account->balance);
        }
    }
    /* Withdrawal accepts positive amounts in multiples of 100 only. */
    else if (sscanf(msg, "#TXN:WITHDRAW#AMOUNT:%f", &amount) == 1) {
        User *account = find_user(logged_in_tag);
        if (account == NULL) {
            snprintf(reply, sizeof reply, "@ERR#NO_USER$");
        } else if (amount <= 0.0f || amount != (float)((int)amount) ||
                   ((int)amount % 100) != 0) {
            /* Always terminate protocol replies with '$'. */
            snprintf(reply, sizeof reply, "@ERR#INVALID_AMOUNT$");
        } else if (amount > account->balance) {
            snprintf(reply, sizeof reply, "@ERR#INSUFFICIENT_BALANCE$");
        } else {
            account->balance -= amount;
            save_users();
            log_transaction(account->tag_id, "Withdraw", amount);
            snprintf(reply, sizeof reply, "@OK#BALANCE:%.2f$", account->balance);
        }
    }
    else {
        snprintf(reply, sizeof reply, "@ERR#UNKNOWN_CMD$");
    }

    printf("RX: %s   TX: %s\n", msg, reply);
    serialPutString(fd, reply);
}


int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <serial-device>\n", argv[0]);
        fprintf(stderr, "Example: %s /dev/ttyUSB0\n", argv[0]);
        return 1;
    }

    /* Load account records before opening the serial port. */
    user_count = load_users();
    printf("Loaded %d users from users.txt\n", user_count);

    /* Connect to the MCU using the supplied serial device. */
    int fd = serialOpen(argv[1], BAUD_RATE);
    if (fd < 0) {
        fprintf(stderr, "Unable to open serial device %s: %s\n",
                argv[1], strerror(errno));
        return 1;
    }
    printf("Serial port %s open at %d baud. Waiting for MCU...\n",
           argv[1], BAUD_RATE);

    char msg_buf[MSG_BUF_LEN];

    /* Continuously receive and process MCU requests. */
    for (;;) {
        int received_len = serialGetString(fd, msg_buf, sizeof msg_buf);
        if (received_len < 0) {
            
            continue;
        }
        if (received_len == 0) {
            continue; 
        }
        handle_message(fd, msg_buf);
    }

    serialClose(fd);
    return 0;
}
