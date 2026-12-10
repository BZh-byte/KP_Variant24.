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

