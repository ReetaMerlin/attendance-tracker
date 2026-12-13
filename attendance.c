/*
 * Student Attendance Tracker - C backend
 * Called by the Streamlit app (app.py) through command-line arguments.
 *
 * Commands:
 *   attendance add <roll> <name>
 *   attendance mark <date> <roll> <P|A>
 *   attendance students
 *   attendance report <date>
 *   attendance summary
 *   attendance delete <roll>
 *
 * Data files (created automatically in the working folder):
 *   students.txt    -> roll,name
 *   attendance.txt  -> date,roll,status
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define STUDENTS "students.txt"
#define ATTEND   "attendance.txt"
#define TEMP     "temp.txt"
#define LINE     256

/* Returns 1 if the roll number is already in students.txt */
static int student_exists(const char *roll)
{
    FILE *f = fopen(STUDENTS, "r");
    char line[LINE];
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char *tok = strtok(line, ",\n");
        if (tok && strcmp(tok, roll) == 0) {
            fclose(f);
            return 1;
        }
    }
    fclose(f);
    return 0;
}

/* Returns 'P', 'A' or 'N' (not marked) for a roll number on a date */
static char get_status(const char *date, const char *roll)
{
    FILE *f = fopen(ATTEND, "r");
    char line[LINE], result = 'N';
    if (!f) return 'N';
    while (fgets(line, sizeof line, f)) {
        char *d  = strtok(line, ",");
        char *r  = strtok(NULL, ",");
        char *st = strtok(NULL, ",\n");
        if (d && r && st && strcmp(d, date) == 0 && strcmp(r, roll) == 0)
            result = st[0];
    }
    fclose(f);
    return result;
}

/* Removes every line of a file whose idx-th field equals roll. Returns count removed. */
static int remove_roll(const char *file, int idx, const char *roll)
{
    FILE *f = fopen(file, "r");
    FILE *t;
    char line[LINE], copy[LINE];
    int removed = 0, i;

    if (!f) return 0;
    t = fopen(TEMP, "w");
    if (!t) { fclose(f); return 0; }

    while (fgets(line, sizeof line, f)) {
        char *tok;
        strcpy(copy, line);
        tok = strtok(copy, ",\n");
        for (i = 0; i < idx && tok; i++)
            tok = strtok(NULL, ",\n");
        if (tok && strcmp(tok, roll) == 0) {
            removed++;
            continue;
        }
        fputs(line, t);
    }
    fclose(f);
    fclose(t);
    remove(file);
    rename(TEMP, file);
    return removed;
}

static void add_student(const char *roll, const char *name)
{
    FILE *f;
    char clean[LINE];
    int i;

    if (student_exists(roll)) {
        printf("ERROR: Roll number already exists\n");
        return;
    }
    /* commas would break the file format, so replace them */
    strncpy(clean, name, LINE - 1);
    clean[LINE - 1] = '\0';
    for (i = 0; clean[i]; i++)
        if (clean[i] == ',') clean[i] = ' ';

    f = fopen(STUDENTS, "a");
    if (!f) {
        printf("ERROR: Cannot open students file\n");
        return;
    }
    fprintf(f, "%s,%s\n", roll, clean);
    fclose(f);
    printf("OK: Student added\n");
}

static void mark(const char *date, const char *roll, const char *status)
{
    FILE *f, *t;
    char line[LINE], copy[LINE];

    if (strcmp(status, "P") != 0 && strcmp(status, "A") != 0) {
        printf("ERROR: Status must be P or A\n");
        return;
    }
    if (!student_exists(roll)) {
        printf("ERROR: Roll number not found\n");
        return;
    }
    t = fopen(TEMP, "w");
    if (!t) {
        printf("ERROR: Cannot write file\n");
        return;
    }
    /* copy old records, skipping any earlier entry for the same date and roll */
    f = fopen(ATTEND, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            char *d, *r;
            strcpy(copy, line);
            d = strtok(copy, ",");
            r = strtok(NULL, ",");
            if (d && r && strcmp(d, date) == 0 && strcmp(r, roll) == 0)
                continue;
            fputs(line, t);
        }
        fclose(f);
    }
    fprintf(t, "%s,%s,%s\n", date, roll, status);
    fclose(t);
    remove(ATTEND);
    rename(TEMP, ATTEND);
    printf("OK: Attendance saved\n");
}

static void list_students(void)
{
    FILE *f = fopen(STUDENTS, "r");
    char line[LINE];
    if (!f) return;
    while (fgets(line, sizeof line, f))
        printf("%s", line);
    fclose(f);
}

static void report(const char *date)
{
    FILE *f = fopen(STUDENTS, "r");
    char line[LINE];
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char *roll = strtok(line, ",\n");
        char *name = strtok(NULL, "\n");
        if (roll && name)
            printf("%s,%s,%c\n", roll, name, get_status(date, roll));
    }
    fclose(f);
}

static void summary(void)
{
    FILE *s = fopen(STUDENTS, "r");
    char line[LINE];
    if (!s) return;
    while (fgets(line, sizeof line, s)) {
        char *roll = strtok(line, ",\n");
        char *name = strtok(NULL, "\n");
        int present = 0, total = 0;
        FILE *a;

        if (!roll || !name) continue;
        a = fopen(ATTEND, "r");
        if (a) {
            char rec[LINE];
            while (fgets(rec, sizeof rec, a)) {
                char *d  = strtok(rec, ",");
                char *r  = strtok(NULL, ",");
                char *st = strtok(NULL, ",\n");
                if (d && r && st && strcmp(r, roll) == 0) {
                    total++;
                    if (st[0] == 'P') present++;
                }
            }
            fclose(a);
        }
        printf("%s,%s,%d,%d\n", roll, name, present, total);
    }
    fclose(s);
}

static void delete_student(const char *roll)
{
    if (!student_exists(roll)) {
        printf("ERROR: Roll number not found\n");
        return;
    }
    remove_roll(STUDENTS, 0, roll);
    remove_roll(ATTEND, 1, roll);
    printf("OK: Student and attendance records deleted\n");
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        printf("ERROR: No command given\n");
        return 1;
    }
    if (!strcmp(argv[1], "add") && argc == 4)
        add_student(argv[2], argv[3]);
    else if (!strcmp(argv[1], "mark") && argc == 5)
        mark(argv[2], argv[3], argv[4]);
    else if (!strcmp(argv[1], "students"))
        list_students();
    else if (!strcmp(argv[1], "report") && argc == 3)
        report(argv[2]);
    else if (!strcmp(argv[1], "summary"))
        summary();
    else if (!strcmp(argv[1], "delete") && argc == 3)
        delete_student(argv[2]);
    else {
        printf("ERROR: Invalid command or arguments\n");
        return 1;
    }
    return 0;
}
