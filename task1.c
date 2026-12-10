#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_EVENTS 100
#define INPUT_FILE "input.txt"
#define ARCHIVE_FILE "archive.txt"
#define LINE_SIZE 256

typedef struct {
    int h;
    int m;
    int node;
    int sessions;
    double latency;
} Event;

typedef struct {
    int received;
    int invalid;
    int duplicates;
    int archived;
    int archive_batches;
} Statistics;

/* Объявления функций располагаются до main(). */
int parseEvent(const char *line, Event *event);
int isDuplicate(const Event *first, const Event *second);
int filterDuplicates(Event events[], int count, int *duplicatesRemoved);
int shouldArchive(const Event events[], int count, int capacity);
int minutesBetween(const Event *first, const Event *last);
int writeArchive(const Event events[], int count, const char *fileName);
void printEvent(const Event *event);
int processBuffer(Event buffer[], int *count, Statistics *stats, const char *archiveName);
void printStatistics(const Statistics *stats);

int main(void)
{
    FILE *input;
    Event buffer[MAX_EVENTS];
    int count = 0;
    char line[LINE_SIZE];
    Statistics stats = { 0, 0, 0, 0, 0 };

    input = fopen(INPUT_FILE, "r");
    if (input == NULL) {
        printf("Не удалось открыть файл %s.\n", INPUT_FILE);
        printf("Создайте файл и поместите в него сообщения видеоконференций.\n");
        return 1;
    }

    /* При каждом запуске создаётся новый архив, чтобы результаты теста не смешивались. */
    {
        FILE *archive = fopen(ARCHIVE_FILE, "w");
        if (archive == NULL) {
            printf("Не удалось создать файл архива %s.\n", ARCHIVE_FILE);
            fclose(input);
            return 1;
        }
        fclose(archive);
    }

    printf("Обработка сообщений сервиса видеоконференций\n\n");

    while (fgets(line, sizeof(line), input) != NULL) {
        Event event;
        stats.received++;

        if (parseEvent(line, &event) == 0) {
            stats.invalid++;
            printf("Сообщение %d пропущено: неверный формат или значения.\n", stats.received);
            continue;
        }

        if (count >= MAX_EVENTS) {
            /* Защитная обработка: буфер не переполняется даже при ошибке регламента. */
            if (processBuffer(buffer, &count, &stats, ARCHIVE_FILE) == 0) {
                fclose(input);
                return 1;
            }
        }

        buffer[count++] = event;
        printf("Получено: ");
        printEvent(&event);

        if (shouldArchive(buffer, count, MAX_EVENTS)) {
            printf("\nРегламент архивации выполнен. Обработка буфера...\n");
            if (processBuffer(buffer, &count, &stats, ARCHIVE_FILE) == 0) {
                fclose(input);
                return 1;
            }
        }
    }

    fclose(input);

    /* Остаток буфера записывается при завершении входного файла. */
    if (count > 0) {
        printf("\nОбработка оставшихся записей в конце файла...\n");
        if (processBuffer(buffer, &count, &stats, ARCHIVE_FILE) == 0) {
            return 1;
        }
    }

    printf("\nСодержимое сформированного архива:\n");
    {
        FILE *archive = fopen(ARCHIVE_FILE, "r");
        Event event;
        if (archive != NULL) {
            char archiveLine[LINE_SIZE];
            while (fgets(archiveLine, sizeof(archiveLine), archive) != NULL) {
                printf("%s", archiveLine);
            }
            fclose(archive);
        }
        (void)event;
    }

    printf("\n");
    printStatistics(&stats);
    return 0;
}

/* Разбирает строку формата HH:MM node sessions latency. */
int parseEvent(const char *line, Event *event)
{
    int fieldsRead;
    int consumed = 0;
    const char *tail;

    if (line == NULL || event == NULL) {
        return 0;
    }

    fieldsRead = sscanf(line, "%d:%d %d %d %lf %n",
        &event->h, &event->m, &event->node, &event->sessions,
        &event->latency, &consumed);

    if (fieldsRead != 5) {
        return 0;
    }

    tail = line + consumed;
    while (*tail != '\0') {
        if (!isspace((unsigned char)*tail)) {
            return 0;
        }
        tail++;
    }

    if (event->h < 0 || event->h > 23 ||
        event->m < 0 || event->m > 59 ||
        event->node < 0 || event->sessions < 0 || event->latency < 0.0) {
        return 0;
    }

    return 1;
}

/* Две записи являются дубликатами, если совпадают node, sessions и latency. */
int isDuplicate(const Event *first, const Event *second)
{
    if (first == NULL || second == NULL) {
        return 0;
    }

    return first->node == second->node &&
        first->sessions == second->sessions &&
        first->latency == second->latency;
}

/* Удаляет повторные записи, сохраняя первое вхождение и исходный порядок. */
int filterDuplicates(Event events[], int count, int *duplicatesRemoved)
{
    int i;
    int j;
    int uniqueCount = 0;

    if (events == NULL || duplicatesRemoved == NULL || count < 0) {
        return -1;
    }

    *duplicatesRemoved = 0;
    for (i = 0; i < count; i++) {
        int duplicate = 0;
        for (j = 0; j < uniqueCount; j++) {
            if (isDuplicate(&events[i], &events[j])) {
                duplicate = 1;
                break;
            }
        }
        if (duplicate) {
            (*duplicatesRemoved)++;
        }
        else {
            events[uniqueCount++] = events[i];
        }
    }

    return uniqueCount;
}

/* Возвращает разницу времени в минутах с учётом перехода через полночь. */
int minutesBetween(const Event *first, const Event *last)
{
    int start;
    int finish;

    if (first == NULL || last == NULL) {
        return 0;
    }

    start = first->h * 60 + first->m;
    finish = last->h * 60 + last->m;
    if (finish < start) {
        finish += 24 * 60;
    }
    return finish - start;
}

