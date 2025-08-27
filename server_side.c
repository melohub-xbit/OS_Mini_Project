// Educational Management System Server
// Academia Server

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <semaphore.h>

#define LISTEN_PORT 8000
#define MAX_CONNECTIONS 100
#define MSG_SIZE 1024
#define MAX_SEATS 10
#define MAX_USER_COUNT 1000
#define MAX_COURSE_COUNT 1000
#define MAX_REGISTRATION_COUNT 10000
#define STR_LENGTH 256

// Semaphore for controlling access to critical sections
sem_t access_lock;

// User role enum
enum Role {
    ADMIN = 1,
    STUDENT = 2,
    INSTRUCTOR = 3
};

// User data structure
typedef struct {
    int uid;
    char login[STR_LENGTH];
    char pass[STR_LENGTH];
    enum Role role;
    int is_active; // 1 for active, 0 for inactive
} Account;

// Course data structure
typedef struct {
    int cid;
    char course_code[STR_LENGTH];
    char title[STR_LENGTH];
    int instructor_id;
    int max_capacity;
    int current_enrollment;
} Subject;

// Enrollment data structure
typedef struct {
    int STUDENT_id;
    int subject_id;
} Registration;

// Global data storage
Account* account_db = NULL;
int account_count = 0;
Subject* subject_db = NULL;
int subject_count = 0;
Registration* registration_db = NULL;
int registration_count = 0;

// Data file paths
const char* ACCOUNT_FILE = "accounts.txt";
const char* SUBJECT_FILE = "subjects.txt";
const char* REGISTRATION_FILE = "registrations.txt";

// Acquire read lock on file
void getReadAccess(const char* filename) {
    int fd = open(filename, O_RDONLY);
    if (fd != -1) {
        flock(fd, LOCK_SH);
        close(fd);
    }
}

// Acquire write lock on file
void getWriteAccess(const char* filename) {
    int fd = open(filename, O_WRONLY | O_CREAT, 0644);
    if (fd != -1) {
        flock(fd, LOCK_EX);
        close(fd);
    }
}

// Release lock on file
void releaseAccess(const char* filename) {
    int fd = open(filename, O_RDONLY);
    if (fd != -1) {
        flock(fd, LOCK_UN);
        close(fd);
    }
}

// Find account by ID
Account* findAccountById(int id) {
    for (int i = 0; i < account_count; i++) {
        if (account_db[i].uid == id) {
            return &account_db[i];
        }
    }
    return NULL;
}

// Find account by username
Account* findAccountByUsername(const char* username) {
    for (int i = 0; i < account_count; i++) {
        if (strcmp(account_db[i].login, username) == 0) {
            return &account_db[i];
        }
    }
    return NULL;
}

// Find subject by ID
Subject* findSubjectById(int id) {
    for (int i = 0; i < subject_count; i++) {
        if (subject_db[i].cid == id) {
            return &subject_db[i];
        }
    }
    return NULL;
}

// Find subject by code
Subject* findSubjectByCode(const char* code) {
    for (int i = 0; i < subject_count; i++) {
        if (strcmp(subject_db[i].course_code, code) == 0) {
            return &subject_db[i];
        }
    }
    return NULL;
}

// Check if student is enrolled in course
int checkRegistration(int STUDENT_id, int subject_id) {
    for (int i = 0; i < registration_count; i++) {
        if (registration_db[i].STUDENT_id == STUDENT_id && 
            registration_db[i].subject_id == subject_id) {
            return 1;
        }
    }
    return 0;
}

// Load data from storage files
void initializeData() {
    FILE* file;
    char line[1024];
    
    // Load accounts
    file = fopen(ACCOUNT_FILE, "r");
    if (file) {
        while (fgets(line, sizeof(line), file)) {
            Account account;
            char role_str[20];
            int active;
            
            // Parse account data
            sscanf(line, "%d %s %s %s %d", &account.uid, account.login, account.pass, role_str, &active);
            
            // Convert role string to enum
            if (strcmp(role_str, "ADMIN") == 0) account.role = ADMIN;
            else if (strcmp(role_str, "STUDENT") == 0) account.role = STUDENT;
            else if (strcmp(role_str, "INSTRUCTOR") == 0) account.role = INSTRUCTOR;
            
            account.is_active = active;
            
            // Add to accounts array
            account_db = (Account*)realloc(account_db, (account_count + 1) * sizeof(Account));
            account_db[account_count++] = account;
        }
        fclose(file);
    } else {
        // Create default admin account if file doesn't exist
        Account admin;
        admin.uid = 1;
        strcpy(admin.login, "admin");
        strcpy(admin.pass, "admin123");
        admin.role = ADMIN;
        admin.is_active = 1;
        account_db = (Account*)realloc(account_db, (account_count + 1) * sizeof(Account));
        account_db[account_count++] = admin;

        file = fopen(ACCOUNT_FILE, "w");
        fprintf(file, "%d %s %s ADMIN %d\n", admin.uid, admin.login, admin.pass, admin.is_active);
        fclose(file);
    }

    // Load subjects
    file = fopen(SUBJECT_FILE, "r");
    if (file) {
        while (fgets(line, sizeof(line), file)) {
            Subject subject;
            char temp[1024];
            // Parse subject data
            if (sscanf(line, "%d %s %d %d %d %[^\n]", &subject.cid, subject.course_code, 
                      &subject.instructor_id, &subject.max_capacity, 
                      &subject.current_enrollment, temp) >= 5) {
                strcpy(subject.title, temp);
                subject_db = (Subject*)realloc(subject_db, (subject_count + 1) * sizeof(Subject));
                subject_db[subject_count++] = subject;
            }
        }
        fclose(file);
    }

    // Load registrations
    file = fopen(REGISTRATION_FILE, "r");
    if (file) {
        while (fgets(line, sizeof(line), file)) {
            Registration registration;
            sscanf(line, "%d %d", &registration.STUDENT_id, &registration.subject_id);
            registration_db = (Registration*)realloc(registration_db, 
                                                   (registration_count + 1) * sizeof(Registration));
            registration_db[registration_count++] = registration;
        }
        fclose(file);
    }
}

// Save data to storage files
void saveData() {
    sem_wait(&access_lock);

    // Save accounts
    FILE* account_file = fopen(ACCOUNT_FILE, "w");
    for (int i = 0; i < account_count; i++) {
        const char* role_str = account_db[i].role == ADMIN ? "ADMIN" : 
                             account_db[i].role == STUDENT ? "STUDENT" : "INSTRUCTOR";
        fprintf(account_file, "%d %s %s %s %d\n", account_db[i].uid, account_db[i].login, 
                account_db[i].pass, role_str, account_db[i].is_active);
    }
    fclose(account_file);

    // Save subjects
    FILE* subject_file = fopen(SUBJECT_FILE, "w");
    for (int i = 0; i < subject_count; i++) {
        fprintf(subject_file, "%d %s %d %d %d %s\n", subject_db[i].cid, subject_db[i].course_code, 
                subject_db[i].instructor_id, subject_db[i].max_capacity, 
                subject_db[i].current_enrollment, subject_db[i].title);
    }
    fclose(subject_file);

    // Save registrations
    FILE* registration_file = fopen(REGISTRATION_FILE, "w");
    for (int i = 0; i < registration_count; i++) {
        fprintf(registration_file, "%d %d\n", registration_db[i].STUDENT_id, registration_db[i].subject_id);
    }
    fclose(registration_file);

    sem_post(&access_lock);
}

// User authentication
char* authenticateUser(const char* username, const char* password) {
    char* response = (char*)malloc(MSG_SIZE);
    for (int i = 0; i < account_count; i++) {
        if (strcmp(account_db[i].login, username) == 0 && 
            strcmp(account_db[i].pass, password) == 0) {
            if (!account_db[i].is_active) {
                strcpy(response, "LOGIN_FAILED Account deactivated");
                return response;
            }
            const char* role_str = account_db[i].role == ADMIN ? "ADMIN" : 
                                 account_db[i].role == STUDENT ? "STUDENT" : "FACULTY";
            sprintf(response, "LOGIN_SUCCESS %s %d", role_str, account_db[i].uid);
            return response;
        }
    }
    strcpy(response, "LOGIN_FAILED Invalid credentials");
    return response;
}

// Process ADMIN requests
char* processAdminRequest(const char* request, int admin_id) {
    char* response = (char*)malloc(MSG_SIZE);
    Account* admin = findAccountById(admin_id);
    if (!admin || admin->role != ADMIN) {
        strcpy(response, "Access denied");
        return response;
    }

    char* token = strtok((char*)request, " ");
    if (!token) {
        strcpy(response, "Invalid admin request");
        return response;
    }

    char cmd[50];
    strcpy(cmd, token);

    if (strcmp(cmd, "ADD_STUDENT") == 0) {
        char* username = strtok(NULL, " ");
        char* password = strtok(NULL, " ");
        if (!username || !password) {
            strcpy(response, "Invalid format");
            return response;
        }
        if (findAccountByUsername(username)) {
            sprintf(response, "Student with username %s already exists", username);
            return response;
        }
        Account student;
        student.uid = account_count ? account_db[account_count-1].uid + 1 : 1;
        strncpy(student.login, username, STR_LENGTH-1);
        student.login[STR_LENGTH-1] = '\0';
        strncpy(student.pass, password, STR_LENGTH-1);
        student.pass[STR_LENGTH-1] = '\0';
        student.role = STUDENT;
        student.is_active = 1;
        account_db = (Account*)realloc(account_db, (account_count + 1) * sizeof(Account));
        account_db[account_count++] = student;
        saveData();
        sprintf(response, "Student added successfully with ID %d", student.uid);
    }
    else if (strcmp(cmd, "ADD_FACULTY") == 0) {
        char* username = strtok(NULL, " ");
        char* password = strtok(NULL, " ");
        if (!username || !password) {
            strcpy(response, "Invalid format");
            return response;
        }
        if (findAccountByUsername(username)) {
            sprintf(response, "Faculty with username %s already exists", username);
            return response;
        }
        Account instructor;
        instructor.uid = account_count ? account_db[account_count-1].uid + 1 : 1;
        strncpy(instructor.login, username, STR_LENGTH-1);
        instructor.login[STR_LENGTH-1] = '\0';
        strncpy(instructor.pass, password, STR_LENGTH-1);
        instructor.pass[STR_LENGTH-1] = '\0';
        instructor.role = INSTRUCTOR;
        instructor.is_active = 1;
        account_db = (Account*)realloc(account_db, (account_count + 1) * sizeof(Account));
        account_db[account_count++] = instructor;
        saveData();
        sprintf(response, "Faculty added successfully with ID %d", instructor.uid);
    }
    else if (strcmp(cmd, "TOGGLE_STUDENT") == 0) {
        char* student_id_str = strtok(NULL, " ");
        
        // Case 1: No student ID provided - just return the list
        if (!student_id_str) {
            char* student_list = (char*)malloc(MSG_SIZE);
            strcpy(student_list, "List of students:\n");
            int student_count = 0;
            
            for (int i = 0; i < account_count; i++) {
                if (account_db[i].role == STUDENT) {
                    char line[1024];
                    snprintf(line, sizeof(line), "ID: %d, Username: %s, Status: %s\n", 
                            account_db[i].uid, account_db[i].login, 
                            account_db[i].is_active ? "Active" : "Inactive");
                    strncat(student_list, line, MSG_SIZE - strlen(student_list) - 1);
                    student_count++;
                }
            }
            
            if (student_count == 0) {
                strcat(student_list, "No students found in the system.\n");
            }
            
            strcpy(response, student_list);
            free(student_list);
            return response;
        }
        
        // Case 2: Student ID provided - toggle the student's status
        int student_id = atoi(student_id_str);
        Account* student = findAccountById(student_id);
        if (!student || student->role != STUDENT) {
            strcpy(response, "Student not found");
            return response;
        }
        student->is_active = !student->is_active;
        saveData();
        sprintf(response, "Student %s %s successfully", student->login, 
                student->is_active ? "activated" : "deactivated");
    }
    else if (strcmp(cmd, "UPDATE_USER") == 0) {
        char* user_id_str = strtok(NULL, " ");
        char* field = strtok(NULL, " ");
        char* value = strtok(NULL, " ");
        if (!user_id_str || !field || !value) {
            strcpy(response, "Invalid format");
            return response;
        }
        int user_id = atoi(user_id_str);
        Account* user = findAccountById(user_id);
        if (!user) {
            strcpy(response, "User not found");
            return response;
        }
        if (strcmp(field, "password") == 0) {
            strncpy(user->pass, value, STR_LENGTH-1);
            user->pass[STR_LENGTH-1] = '\0';
            saveData();
            strcpy(response, "Password updated successfully");
        }
        else if (strcmp(field, "username") == 0) {
            if (findAccountByUsername(value)) {
                sprintf(response, "Username %s already exists", value);
            } else {
                strncpy(user->login, value, STR_LENGTH-1);
                user->login[STR_LENGTH-1] = '\0';
                saveData();
                strcpy(response, "Username updated successfully");
            }
        }
        else {
            strcpy(response, "Invalid field to update");
        }
    }
    else if (strcmp(cmd, "VIEW_USERS") == 0) {
        char* result = (char*)malloc(MSG_SIZE);
        strcpy(result, "Users list:\n");
        for (int i = 0; i < account_count; i++) {
            const char* role_str = account_db[i].role == ADMIN ? "ADMIN" : 
                                 account_db[i].role == STUDENT ? "STUDENT" : "FACULTY";
            char line[1024];
            snprintf(line, sizeof(line), "ID: %d, Username: %s, Type: %s, Status: %s\n", 
                    account_db[i].uid, account_db[i].login, role_str, 
                    account_db[i].is_active ? "Active" : "Inactive");
            strncat(result, line, MSG_SIZE - strlen(result) - 1);
        }
        strcpy(response, result);
        free(result);
    }
    else if (strcmp(cmd, "VIEW_COURSES") == 0) {
        getReadAccess(SUBJECT_FILE);
        char* result = (char*)malloc(MSG_SIZE);
        strcpy(result, "Courses list:\n");
        for (int i = 0; i < subject_count; i++) {
            Account* instructor = findAccountById(subject_db[i].instructor_id);
            char line[1024];
            snprintf(line, sizeof(line), "ID: %d, Code: %s, Name: %s, Faculty: %s, Seats: %d/%d\n", 
                    subject_db[i].cid, subject_db[i].course_code, subject_db[i].title, 
                    instructor ? instructor->login : "Unknown", 
                    subject_db[i].current_enrollment, subject_db[i].max_capacity);
            strncat(result, line, MSG_SIZE - strlen(result) - 1);
        }
        releaseAccess(SUBJECT_FILE);
        strcpy(response, result);
        free(result);
    }
    else {
        strcpy(response, "Invalid admin command");
    }

    return response;
}

// Process student requests
char* processSTUDENTRequest(const char* request, int STUDENT_id) {
    char* response = (char*)malloc(MSG_SIZE);
    Account* student = findAccountById(STUDENT_id);
    if (!student || student->role != STUDENT) {
        strcpy(response, "Access denied");
        return response;
    }

    char* token = strtok((char*)request, " ");
    if (!token) {
        strcpy(response, "Invalid student request");
        return response;
    }

    char cmd[50];
    strcpy(cmd, token);

    if (strcmp(cmd, "ENROLL") == 0) {
        char* course_code = strtok(NULL, " ");
        if (!course_code) {
            strcpy(response, "Invalid format");
            return response;
        }
        getWriteAccess(SUBJECT_FILE);
        getWriteAccess(REGISTRATION_FILE);
        Subject* subject = findSubjectByCode(course_code);
        if (!subject) {
            releaseAccess(SUBJECT_FILE);
            releaseAccess(REGISTRATION_FILE);
            strcpy(response, "Course not found");
            return response;
        }
        if (checkRegistration(student->uid, subject->cid)) {
            releaseAccess(SUBJECT_FILE);
            releaseAccess(REGISTRATION_FILE);
            strcpy(response, "Already enrolled in this course");
            return response;
        }
        if (subject->current_enrollment >= subject->max_capacity) {
            releaseAccess(SUBJECT_FILE);
            releaseAccess(REGISTRATION_FILE);
            strcpy(response, "Course is full");
            return response;
        }
        Registration registration;
        registration.STUDENT_id = student->uid;
        registration.subject_id = subject->cid;
        registration_db = (Registration*)realloc(registration_db, 
                                              (registration_count + 1) * sizeof(Registration));
        registration_db[registration_count++] = registration;
        subject->current_enrollment++;
        saveData();
        releaseAccess(SUBJECT_FILE);
        releaseAccess(REGISTRATION_FILE);
        sprintf(response, "Successfully enrolled in %s - %s", subject->course_code, subject->title);
    }
    else if (strcmp(cmd, "UNENROLL") == 0) {
        char* course_code = strtok(NULL, " ");
        if (!course_code) {
            strcpy(response, "Invalid format");
            return response;
        }
        getWriteAccess(SUBJECT_FILE);
        getWriteAccess(REGISTRATION_FILE);
        Subject* subject = findSubjectByCode(course_code);
        if (!subject) {
            releaseAccess(SUBJECT_FILE);
            releaseAccess(REGISTRATION_FILE);
            strcpy(response, "Course not found");
            return response;
        }
        int found = 0;
        for (int i = 0; i < registration_count; i++) {
            if (registration_db[i].STUDENT_id == student->uid && 
                registration_db[i].subject_id == subject->cid) {
                for (int j = i; j < registration_count-1; j++) {
                    registration_db[j] = registration_db[j+1];
                }
                registration_count--;
                registration_db = (Registration*)realloc(registration_db, 
                                                      registration_count * sizeof(Registration));
                found = 1;
                break;
            }
        }
        if (!found) {
            releaseAccess(SUBJECT_FILE);
            releaseAccess(REGISTRATION_FILE);
            strcpy(response, "Not enrolled in this course");
            return response;
        }
        subject->current_enrollment--;
        saveData();
        releaseAccess(SUBJECT_FILE);
        releaseAccess(REGISTRATION_FILE);
        sprintf(response, "Successfully unenrolled from %s - %s", subject->course_code, subject->title);
    }
    else if (strcmp(cmd, "VIEW_ENROLLED") == 0) {
        getReadAccess(SUBJECT_FILE);
        getReadAccess(REGISTRATION_FILE);
        char* result = (char*)malloc(MSG_SIZE);
        strcpy(result, "Enrolled courses:\n");
        int has_enrollments = 0;
        for (int i = 0; i < registration_count; i++) {
            if (registration_db[i].STUDENT_id == student->uid) {
                Subject* subject = findSubjectById(registration_db[i].subject_id);
                if (subject) {
                    char line[1024];
                    snprintf(line, sizeof(line), "Code: %s, Name: %s\n", subject->course_code, subject->title);
                    strncat(result, line, MSG_SIZE - strlen(result) - 1);
                    has_enrollments = 1;
                }
            }
        }
        releaseAccess(SUBJECT_FILE);
        releaseAccess(REGISTRATION_FILE);
        if (!has_enrollments) {
            strcpy(response, "You are not enrolled in any courses");
        } else {
            strcpy(response, result);
        }
        free(result);
    }
    else if (strcmp(cmd, "VIEW_COURSES") == 0) {
        getReadAccess(SUBJECT_FILE);
        char* result = (char*)malloc(MSG_SIZE);
        strcpy(result, "Available courses:\n");
        for (int i = 0; i < subject_count; i++) {
            Account* instructor = findAccountById(subject_db[i].instructor_id);
            char line[1024];
            snprintf(line, sizeof(line), "Code: %s, Name: %s, Faculty: %s, Available seats: %d/%d\n", 
                    subject_db[i].course_code, subject_db[i].title, 
                    instructor ? instructor->login : "Unknown", 
                    subject_db[i].max_capacity - subject_db[i].current_enrollment, 
                    subject_db[i].max_capacity);
            strncat(result, line, MSG_SIZE - strlen(result) - 1);
        }
        releaseAccess(SUBJECT_FILE);
        strcpy(response, result);
        free(result);
    }
    else if (strcmp(cmd, "CHANGE_PASSWORD") == 0) {
        char* old_password = strtok(NULL, " ");
        char* new_password = strtok(NULL, " ");
        if (!old_password || !new_password) {
            strcpy(response, "Invalid format");
            return response;
        }
        if (strcmp(student->pass, old_password) != 0) {
            strcpy(response, "Incorrect current password");
            return response;
        }
        strncpy(student->pass, new_password, STR_LENGTH-1);
        student->pass[STR_LENGTH-1] = '\0';
        saveData();
        strcpy(response, "Password changed successfully");
    }
    else {
        strcpy(response, "Invalid student command");
    }

    return response;
}

// Process faculty requests
char* processInstructorRequest(const char* request, int instructor_id) {
    char* response = (char*)malloc(MSG_SIZE);
    Account* instructor = findAccountById(instructor_id);
    if (!instructor || instructor->role != INSTRUCTOR) {
        strcpy(response, "Access denied");
        return response;
    }

    char* token = strtok((char*)request, " ");
    if (!token) {
        strcpy(response, "Invalid faculty request");
        return response;
    }

    char cmd[50];
    strcpy(cmd, token);

    if (strcmp(cmd, "ADD_COURSE") == 0) {
        char* course_code = strtok(NULL, " ");
        char* seats_str = strtok(NULL, " ");
        char* course_name = strtok(NULL, "");
        if (!course_code || !seats_str || !course_name) {
            strcpy(response, "Invalid format");
            return response;
        }
        int seats = atoi(seats_str);
        getWriteAccess(SUBJECT_FILE);
        for (int i = 0; i < subject_count; i++) {
            if (strcmp(subject_db[i].course_code, course_code) == 0) {
                               releaseAccess(SUBJECT_FILE);
                sprintf(response, "Course with code %s already exists", course_code);
                return response;
            }
        }
        Subject subject;
        subject.cid = subject_count ? subject_db[subject_count-1].cid + 1 : 1;
        strncpy(subject.course_code, course_code, STR_LENGTH-1);
        subject.course_code[STR_LENGTH-1] = '\0';
        strncpy(subject.title, course_name, STR_LENGTH-1);
        subject.title[STR_LENGTH-1] = '\0';
        subject.instructor_id = instructor->uid;
        subject.max_capacity = seats;
        subject.current_enrollment = 0;
        subject_db = (Subject*)realloc(subject_db, (subject_count + 1) * sizeof(Subject));
        subject_db[subject_count++] = subject;
        saveData();
        releaseAccess(SUBJECT_FILE);
        sprintf(response, "Course added successfully: %s - %s", course_code, course_name);
    }
    else if (strcmp(cmd, "REMOVE_COURSE") == 0) {
        char* course_code = strtok(NULL, " ");
        if (!course_code) {
            strcpy(response, "Invalid format");
            return response;
        }
        getWriteAccess(SUBJECT_FILE);
        getWriteAccess(REGISTRATION_FILE);
        int subject_id = -1;
        for (int i = 0; i < subject_count; i++) {
            if (strcmp(subject_db[i].course_code, course_code) == 0 && 
                subject_db[i].instructor_id == instructor->uid) {
                subject_id = subject_db[i].cid;
                for (int j = i; j < subject_count-1; j++) {
                    subject_db[j] = subject_db[j+1];
                }
                subject_count--;
                subject_db = (Subject*)realloc(subject_db, subject_count * sizeof(Subject));
                break;
            }
        }
        if (subject_id == -1) {
            releaseAccess(SUBJECT_FILE);
            releaseAccess(REGISTRATION_FILE);
            strcpy(response, "Course not found or you don't have permission to remove it");
            return response;
        }
        int new_size = 0;
        for (int i = 0; i < registration_count; i++) {
            if (registration_db[i].subject_id != subject_id) {
                registration_db[new_size] = registration_db[i];
                new_size++;
            }
        }
        registration_count = new_size;
        registration_db = (Registration*)realloc(registration_db, 
                                              registration_count * sizeof(Registration));
        saveData();
        releaseAccess(SUBJECT_FILE);
        releaseAccess(REGISTRATION_FILE);
        sprintf(response, "Course %s removed successfully", course_code);
    }
    else if (strcmp(cmd, "VIEW_ENROLLMENTS") == 0) {
        getReadAccess(SUBJECT_FILE);
        getReadAccess(REGISTRATION_FILE);
        char* result = (char*)malloc(MSG_SIZE);
        strcpy(result, "Course enrollments:\n");
        int has_courses = 0;
        for (int i = 0; i < subject_count; i++) {
            if (subject_db[i].instructor_id == instructor->uid) {
                char line[1024];
                snprintf(line, sizeof(line), "\nCourse: %s - %s\nEnrolled students: %d/%d\n", 
                        subject_db[i].course_code, subject_db[i].title, 
                        subject_db[i].current_enrollment, subject_db[i].max_capacity);
                strncat(result, line, MSG_SIZE - strlen(result) - 1);
                int has_students = 0;
                for (int j = 0; j < registration_count; j++) {
                    if (registration_db[j].subject_id == subject_db[i].cid) {
                        Account* student = findAccountById(registration_db[j].STUDENT_id);
                        if (student) {
                            snprintf(line, sizeof(line), "- %s (ID: %d)\n", student->login, student->uid);
                            strncat(result, line, MSG_SIZE - strlen(result) - 1);
                            has_students = 1;
                        }
                    }
                }
                if (!has_students) {
                    strncat(result, "- No students enrolled yet\n", 
                            MSG_SIZE - strlen(result) - 1);
                }
                has_courses = 1;
            }
        }
        releaseAccess(SUBJECT_FILE);
        releaseAccess(REGISTRATION_FILE);
        if (!has_courses) {
            strcpy(response, "You have not offered any courses");
        } else {
            strcpy(response, result);
        }
        free(result);
    }
    else if (strcmp(cmd, "VIEW_COURSES") == 0) {
        getReadAccess(SUBJECT_FILE);
        char* result = (char*)malloc(MSG_SIZE);
        strcpy(result, "Your courses:\n");
        int has_courses = 0;
        for (int i = 0; i < subject_count; i++) {
            if (subject_db[i].instructor_id == instructor->uid) {
                char line[1024];
                snprintf(line, sizeof(line), "Code: %s, Name: %s, Enrollment: %d/%d\n", 
                        subject_db[i].course_code, subject_db[i].title, 
                        subject_db[i].current_enrollment, subject_db[i].max_capacity);
                strncat(result, line, MSG_SIZE - strlen(result) - 1);
                has_courses = 1;
            }
        }
        releaseAccess(SUBJECT_FILE);
        if (!has_courses) {
            strcpy(response, "You have not offered any courses");
        } else {
            strcpy(response, result);
        }
        free(result);
    }
    else if (strcmp(cmd, "CHANGE_PASSWORD") == 0) {
        char* old_password = strtok(NULL, " ");
        char* new_password = strtok(NULL, " ");
        if (!old_password || !new_password) {
            strcpy(response, "Invalid format");
            return response;
        }
        if (strcmp(instructor->pass, old_password) != 0) {
            strcpy(response, "Incorrect current password");
            return response;
        }
        strncpy(instructor->pass, new_password, STR_LENGTH-1);
        instructor->pass[STR_LENGTH-1] = '\0';
        saveData();
        strcpy(response, "Password changed successfully");
    }
    else {
        strcpy(response, "Invalid faculty command");
    }

    return response;
}

// Process client requests
char* processClientRequest(const char* request, int client_sock) {
    char* response = (char*)malloc(MSG_SIZE);
    response[0] = '\0';

    char* token = strtok((char*)request, " ");
    if (!token) {
        strcpy(response, "Invalid request format");
        return response;
    }

    char cmd[50];
    strcpy(cmd, token);

    // Handle login request
    if (strcmp(cmd, "LOGIN") == 0) {
        char* username = strtok(NULL, " ");
        char* password = strtok(NULL, " ");
        if (username && password) {
            strcpy(response, authenticateUser(username, password));
        } else {
            strcpy(response, "Invalid login format");
        }
    }
    // Handle role-specific requests
    else if (strcmp(cmd, "ADMIN") == 0 || strcmp(cmd, "STUDENT") == 0 || 
             strcmp(cmd, "FACULTY") == 0) {
        char* id_str = strtok(NULL, " ");
        if (!id_str) {
            strcpy(response, "Invalid request format");
            return response;
        }
        int user_id = atoi(id_str);
        char* sub_request = strtok(NULL, "");
        if (!sub_request) sub_request = "";

        if (strcmp(cmd, "ADMIN") == 0) {
            strcpy(response, processAdminRequest(sub_request, user_id));
        } else if (strcmp(cmd, "STUDENT") == 0) {
            strcpy(response, processSTUDENTRequest(sub_request, user_id));
        } else {
            strcpy(response, processInstructorRequest(sub_request, user_id));
        }
    } else {
        strcpy(response, "Invalid request format");
    }

    return response;
}

// Thread function to handle client connections
void* clientHandler(void* socket_desc) {    
    int sock = *(int*)socket_desc;
    free(socket_desc);

    char buffer[MSG_SIZE] = {0};

    while (1) {
        // Clear buffer
        memset(buffer, 0, MSG_SIZE);

        // Read client message
        ssize_t bytes_read = read(sock, buffer, MSG_SIZE - 1);
        if (bytes_read <= 0) {
            close(sock);
            printf("Client disconnected\n");
            return NULL;
        }

        // Process request
        char* response = processClientRequest(buffer, sock);

        // Send response
        send(sock, response, strlen(response), 0);
        free(response);

        // Check for exit command
        if (strcmp(buffer, "EXIT") == 0) {
            printf("Client requested to exit\n");
            close(sock);
            return NULL;
        }
    }

    return NULL;
}

// Signal handler for shutdown
void shutdownHandler(int sig) {
    printf("\nPerforming cleanup...\n");
    saveData();
    sem_destroy(&access_lock);
    free(account_db);
    free(subject_db);
    free(registration_db);
    exit(sig);
}

int main() {
    // Initialize synchronization
    sem_init(&access_lock, 0, 1);
    
    // Set up signal handling
    signal(SIGINT, shutdownHandler);
    
    // Load data from storage
    initializeData();
    
    // Initialize server socket
    int server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) {
        perror("Failed to create socket");
        exit(-1);
    }
    
    // Configure socket options
    int option = 1;
    if (setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &option, sizeof(option)) < 0) {
        perror("Failed to set socket options");
        exit(-1);
    }
    
    // Configure server address
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(LISTEN_PORT);
    
    // Bind socket to address
    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Failed to bind socket");
        exit(-1);
    }
    
    // Start listening for connections
    if (listen(server_socket, MAX_CONNECTIONS) < 0) {
        perror("Failed to listen");
        exit(-1);
    }
    
    printf("Academia Server started on port %d\n", LISTEN_PORT);
    printf("Waiting for client connections...\n");
    
    // Main server loop
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        
        // Accept new connection
        int* client_sock = (int*)malloc(sizeof(int));
        *client_sock = accept(server_socket, (struct sockaddr *)&client_addr, &addr_len);
        
        if (*client_sock < 0) {
            perror("Failed to accept connection");
            free(client_sock);
            continue;
        }
        
        // Log connection
        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &(client_addr.sin_addr), client_ip, INET_ADDRSTRLEN);
        printf("New connection from %s:%d\n", client_ip, ntohs(client_addr.sin_port));
        
        // Create thread to handle client
        pthread_t thread_id;
        if (pthread_create(&thread_id, NULL, clientHandler, (void*)client_sock) != 0) {
            perror("Failed to create thread");
            close(*client_sock);
            free(client_sock);
            continue;
        }
        
        // Detach thread
        pthread_detach(thread_id);
    }
    
    // Cleanup
    close(server_socket);
    sem_destroy(&access_lock);
    free(account_db);
    free(subject_db);
    free(registration_db);
    
    return 0;
}