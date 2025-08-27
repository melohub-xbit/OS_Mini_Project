// Educational Management System Client
// Academia client

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#include <termios.h>
#include <stdbool.h>

#define SERVER_PORT 8000
#define MSG_SIZE 1024
#define SERVER_ADDRESS "127.0.0.1"
#define USERNAME_MAX 100
#define PASSWORD_MAX 100
#define COURSE_NAME_MAX 100
#define RESPONSE_MAX 1024

// Global state
int sock_descriptor = -1;
bool authenticated = false;
char user_role[20] = "";
int user_ID = -1;
char current_username[USERNAME_MAX] = "";

// Password input
void readPassword(char* pwd) {
    struct termios old_settings, new_settings;
    
    tcgetattr(STDIN_FILENO, &old_settings);
    new_settings = old_settings;
    new_settings.c_lflag &= (~ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &new_settings);
    
    if (fgets(pwd, PASSWORD_MAX, stdin) != NULL) {
        size_t length = strlen(pwd);
        if (length > 0 && pwd[length-1] == '\n') {
            pwd[length-1] = '\0';
        }
    }
    
    tcsetattr(STDIN_FILENO, TCSANOW, &old_settings);
}

// Extract specific part from response
void parseResponseToken(const char* input, char* output, int position) {
    char temp[MSG_SIZE];
    strcpy(temp, input);
    
    char* segment = strtok(temp, " ");
    int i = 0;
    
    while (segment != NULL && i < position) {
        segment = strtok(NULL, " ");
        i++;
    }
    
    if (segment != NULL) {
        strcpy(output, segment);
    } else {
        output[0] = '\0';
    }
}


// Show user details
void showUserDetails() {
    char user_info[100];
    snprintf(user_info, sizeof(user_info), "User: %s (ID: %d)", user_role, user_ID);
    
    printf("%s\n", user_info);
    printf("----------------------------------------\n");
}

// Signal handler for cleanup
void Shutdown(int sig) {
    printf("\nTerminating application...\n");
    if (sock_descriptor != -1) {
        close(sock_descriptor);
    }
    exit(sig);
}


// Communication with server
void transmitMessage(const char* message, char* reply) {
    memset(reply, 0, MSG_SIZE);
    
    if (send(sock_descriptor, message, strlen(message), 0) < 0) {
        fprintf(stderr, "Error: Failed to send message\n");
        strcpy(reply, "ERROR");
        return;
    }
    
    ssize_t bytes = read(sock_descriptor, reply, MSG_SIZE - 1);
    
    if (bytes < 0) {
        fprintf(stderr, "Error: Failed to receive response\n");
        strcpy(reply, "ERROR");
        return;
    }
    
    reply[bytes] = '\0';
}

// Server connection
void initializeConnection() {
    sock_descriptor = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_descriptor < 0) {
        fprintf(stderr, "Error: Unable to create socket\n");
        exit(EXIT_FAILURE);
    }
    
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    
    if (inet_pton(AF_INET, SERVER_ADDRESS, &server_addr.sin_addr) <= 0) {
        fprintf(stderr, "Error: Invalid server address\n");
        exit(EXIT_FAILURE);
    }
    
    if (connect(sock_descriptor, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        fprintf(stderr, "Error: Couldn't Connect - server might be offline\n");
        exit(EXIT_FAILURE);
    }
    
    printf("Successfully connected to Educational Management System\n");
}


// Admin interface
void showAdminInterface() {
    while (authenticated) {
        system("clear");
            printf("----------------------------------------\n");
            printf("Admin Dashboard");
            printf("\n");
            printf("----------------------------------------\n");

        showUserDetails();
        
        printf("1. Register New Student\n");
        printf("2. Register New Faculty\n");
        printf("3. Toggle Student Status\n");
        printf("4. Modify User Information\n");
        printf("5. List All Users\n");
        printf("6. List All Courses\n");
        printf("7. Sign Out\n");
        printf("8. Quit Application\n");
        
        printf("\nSelect option: ");
        
        int selection;
        scanf("%d", &selection);
        getchar(); 
        
        char request[MSG_SIZE];
        char response[MSG_SIZE];
        
        switch (selection) {
            case 1: { // Add Student
                system("clear");
                printf("----------------------------------------\n");
                printf("Register New Student");
                printf("\n");
                printf("----------------------------------------\n");

                
                char username[USERNAME_MAX];
                char password[PASSWORD_MAX];
                
                printf("Enter username: ");
                scanf("%s", username);
                getchar(); 
                
                printf("Enter password: ");
                readPassword(password);
                
                snprintf(request, MSG_SIZE, "ADMIN %d ADD_STUDENT %s %s", user_ID, username, password);
                transmitMessage(request, response);
                
                printf("\n[NOTIFICATION]\n");
                printf("%s", response);
                printf("\n");
                printf("Press Enter to continue...");
                getchar();
                break;
            }
            case 2: { // Add Faculty
                system("clear");
                printf("----------------------------------------\n");
                printf("Register New Faculty");
                printf("\n");
                printf("----------------------------------------\n");

                
                char username[USERNAME_MAX];
                char password[PASSWORD_MAX];
                
                printf("Enter username: ");
                scanf("%s", username);
                getchar(); 
                
                printf("Enter password: ");
                readPassword(password);
                
                snprintf(request, MSG_SIZE, "ADMIN %d ADD_FACULTY %s %s", user_ID, username, password);
                transmitMessage(request, response);
                
                printf("\n[NOTIFICATION]\n");
                printf("%s", response);
                printf("\n");
                printf("Press Enter to continue...");
                getchar();
                break;
            }
            case 3: { // Toggle Student Status
                system("clear");
                printf("----------------------------------------\n");
                printf("Toggle Student Status");
                printf("\n");
                printf("----------------------------------------\n");

                
                snprintf(request, MSG_SIZE, "ADMIN %d TOGGLE_STUDENT", user_ID);
                transmitMessage(request, response);
                
                // Print the student list part of the response
                printf("%s\n", response);

                int student_id;
                
                printf("Enter student ID: ");
                scanf("%d", &student_id);
                getchar(); 
                
                snprintf(request, MSG_SIZE, "ADMIN %d TOGGLE_STUDENT %d", user_ID, student_id);
                transmitMessage(request, response);
                
                printf("\n[NOTIFICATION]\n");
                printf("%s", response);
                printf("\n");
                printf("Press Enter to continue...");
                getchar();
                break;
            }
            case 4: { // Update User
                system("clear");
                printf("----------------------------------------\n");
                printf("Modify User Information");
                printf("\n");
                printf("----------------------------------------\n");

                
                int target_id;
                char field_name[20];
                char new_value[PASSWORD_MAX];
                
                printf("Enter user ID: ");
                scanf("%d", &target_id);
                getchar(); 
                
                printf("Field to update (username/password): ");
                scanf("%s", field_name);
                getchar(); 
                
                if (strcmp(field_name, "password") == 0) {
                    printf("Enter new password: ");
                    readPassword(new_value);
                } else {
                    printf("Enter new value: ");
                    scanf("%s", new_value);
                    getchar(); 
                }
                
                snprintf(request, MSG_SIZE, "ADMIN %d UPDATE_USER %d %s %s", user_ID, target_id, field_name, new_value);
                transmitMessage(request, response);
                
                printf("\n[NOTIFICATION]\n");
                printf("%s", response);
                printf("\n");
                printf("Press Enter to continue...");
                getchar();
                break;
            }
            case 5: { // View Users
                system("clear");
                printf("----------------------------------------\n");
                printf("System Users");
                printf("\n");
                printf("----------------------------------------\n");

                
                snprintf(request, MSG_SIZE, "ADMIN %d VIEW_USERS", user_ID);
                transmitMessage(request, response);
                
                printf("%s\n", response);
                printf("\nPress Enter to continue...\n"); getchar();
                break;
            }
            case 6: { // View Courses
                system("clear");
                printf("----------------------------------------\n");
                printf("System Courses");
                printf("\n");
                printf("----------------------------------------\n");

                
                snprintf(request, MSG_SIZE, "ADMIN %d VIEW_COURSES", user_ID);
                transmitMessage(request, response);
                
                printf("%s\n", response);
                printf("\nPress Enter to continue...\n"); getchar();
                break;
            }
            case 7: { // Logout
                authenticated = false;
                strcpy(user_role, "");
                user_ID = -1;
                printf("You have been signed out.\n");
                printf("\nPress Enter to continue...\n"); getchar();
                return; // Return to login
            }
            case 8: { // Exit
                transmitMessage("EXIT", response);
                Shutdown(0);
                break;
            }
            default:
                printf("\n[WARNING]\n");
                printf("Invalid option selected!\n");
                printf("\nPress Enter to continue...\n"); getchar();
        }
    }
}

// Student interface
void showStudentInterface() {
    while (authenticated) {
        system("clear");
        printf("----------------------------------------\n");
        printf("Student Dashboard");
        printf("\n");
        printf("----------------------------------------\n");

        showUserDetails();
        
        printf("1. Register for Course\n");
        printf("2. Drop Course\n");
        printf("3. View My Courses\n");
        printf("4. Browse Available Courses\n");
        printf("5. Update Password\n");
        printf("6. Sign Out\n");
        printf("7. Quit Application\n");
        
        printf("\nSelect option: ");
        
        int selection;
        scanf("%d", &selection);
        getchar(); 
        
        char request[MSG_SIZE];
        char response[MSG_SIZE];
        
        switch (selection) {
            case 1: { // Enroll in course
                system("clear");
                printf("----------------------------------------\n");
                printf("Course Registration");
                printf("\n");
                printf("----------------------------------------\n");

                
                // Show available courses first
                snprintf(request, MSG_SIZE, "STUDENT %d VIEW_COURSES", user_ID);
                transmitMessage(request, response);
                printf("%s\n", response);
                
                char course_code[20];
                printf("\nEnter course code to register: ");
                scanf("%s", course_code);
                getchar(); 
                
                snprintf(request, MSG_SIZE, "STUDENT %d ENROLL %s", user_ID, course_code);
                transmitMessage(request, response);
                
                printf("\n[NOTIFICATION]\n");
                printf("%s", response);
                printf("\n");
                printf("Press Enter to continue...");
                getchar();
                break;
            }
            case 2: { // Drop course
                system("clear");
                printf("----------------------------------------\n");
                printf("Drop Course");
                printf("\n");
                printf("----------------------------------------\n");

                
                // Show enrolled courses first
                snprintf(request, MSG_SIZE, "STUDENT %d VIEW_ENROLLED", user_ID);
                transmitMessage(request, response);
                printf("%s\n", response);
                
                char course_code[20];
                printf("\nEnter course code to drop: ");
                scanf("%s", course_code);
                getchar(); 
                
                snprintf(request, MSG_SIZE, "STUDENT %d UNENROLL %s", user_ID, course_code);
                transmitMessage(request, response);
                
                printf("\n[NOTIFICATION]\n");
                printf("%s", response);
                printf("\n");
                printf("Press Enter to continue...");
                getchar();
                break;
            }
            case 3: { // View enrolled courses
                system("clear");
                printf("----------------------------------------\n");
                printf("My Enrolled Courses");
                printf("\n");
                printf("----------------------------------------\n");

                
                snprintf(request, MSG_SIZE, "STUDENT %d VIEW_ENROLLED", user_ID);
                transmitMessage(request, response);
                
                printf("%s\n", response);
                printf("\nPress Enter to continue...\n"); getchar();
                break;
            }
            case 4: { // View all courses
                system("clear");
                printf("----------------------------------------\n");
                printf("Available Courses");
                printf("\n");
                printf("----------------------------------------\n");

                
                snprintf(request, MSG_SIZE, "STUDENT %d VIEW_COURSES", user_ID);
                transmitMessage(request, response);
                
                printf("%s\n", response);
                printf("\nPress Enter to continue...\n"); getchar();
                break;
            }
            case 5: { // Change password
                system("clear");
                printf("----------------------------------------\n");
                printf("Update Password");
                printf("\n");
                printf("----------------------------------------\n");

                
                char old_pwd[PASSWORD_MAX];
                char new_pwd[PASSWORD_MAX];
                
                printf("Current password: ");
                readPassword(old_pwd);
                
                printf("\nNew password: ");
                readPassword(new_pwd);
                
                snprintf(request, MSG_SIZE, "STUDENT %d CHANGE_PASSWORD %s %s", user_ID, old_pwd, new_pwd);
                transmitMessage(request, response);
                
                printf("\n[NOTIFICATION]\n");
                printf("%s", response);
                printf("\n");
                printf("Press Enter to continue...");
                getchar();
                break;
            }
            case 6: { // Logout
                authenticated = false;
                strcpy(user_role, "");
                user_ID = -1;
                printf("You have been signed out.\n");
                printf("\nPress Enter to continue...\n"); getchar();
                return; // Return to login
            }
            case 7: { // Exit
                transmitMessage("EXIT", response);
                Shutdown(0);
                break;
            }
            default:
                printf("\n[WARNING]\n");
                printf("Invalid option selected!\n");
                printf("\nPress Enter to continue...\n"); getchar();
        }
    }
}

// Teacher/Faculty interface
void showTeacherInterface() {
    while (authenticated) {
        system("clear");
        printf("----------------------------------------\n");
        printf("Faculty Dashboard");
        printf("\n");
        printf("----------------------------------------\n");

        showUserDetails();
        
        printf("1. Create New Course\n");
        printf("2. Remove Course\n");
        printf("3. View Course Registrations\n");
        printf("4. View My Courses\n");
        printf("5. Update Password\n");
        printf("6. Sign Out\n");
        printf("7. Quit Application\n");
        
        printf("\nSelect option: ");
        
        int selection;
        scanf("%d", &selection);
        getchar(); 
        
        char request[MSG_SIZE];
        char response[MSG_SIZE];
        
        switch (selection) {
            case 1: { // Create course
                system("clear");
                printf("----------------------------------------\n");
                printf("Create New Course");
                printf("\n");
                printf("----------------------------------------\n");

                
                char course_code[20];
                char course_name[COURSE_NAME_MAX];
                int capacity;
                
                printf("Course code: ");
                scanf("%s", course_code);
                getchar(); 
                
                printf("Maximum enrollment: ");
                scanf("%d", &capacity);
                getchar(); 
                
                printf("Course title: ");
                fgets(course_name, COURSE_NAME_MAX, stdin);
                // Remove trailing newline
                size_t len = strlen(course_name);
                if (len > 0 && course_name[len-1] == '\n') {
                    course_name[len-1] = '\0';
                }
                
                snprintf(request, MSG_SIZE, "FACULTY %d ADD_COURSE %s %d %s", 
                         user_ID, course_code, capacity, course_name);
                transmitMessage(request, response);
                
                printf("\n[NOTIFICATION]\n");
                printf("%s", response);
                printf("\n");
                printf("Press Enter to continue...");
                getchar();
                break;
            }
            case 2: { // Remove course
                system("clear");
                printf("----------------------------------------\n");
                printf("Remove Course");
                printf("\n");
                printf("----------------------------------------\n");

                
                // First show faculty's courses
                snprintf(request, MSG_SIZE, "FACULTY %d VIEW_COURSES", user_ID);
                transmitMessage(request, response);
                printf("%s\n", response);
                
                char course_code[20];
                printf("\nEnter course code to remove: ");
                scanf("%s", course_code);
                getchar(); 
                
                snprintf(request, MSG_SIZE, "FACULTY %d REMOVE_COURSE %s", user_ID, course_code);
                transmitMessage(request, response);
                
                printf("\n[NOTIFICATION]\n");
                printf("%s", response);
                printf("\n");
                printf("Press Enter to continue...");
                getchar();
                break;
            }
            case 3: { // View enrollments
                system("clear");
                printf("----------------------------------------\n");
                printf("Course Registrations");
                printf("\n");
                printf("----------------------------------------\n");

                
                snprintf(request, MSG_SIZE, "FACULTY %d VIEW_ENROLLMENTS", user_ID);
                transmitMessage(request, response);
                
                printf("%s\n", response);
                printf("\nPress Enter to continue...\n"); getchar();
                break;
            }
            case 4: { // View faculty courses
                system("clear");
                printf("----------------------------------------\n");
                printf("My Courses");
                printf("\n");
                printf("----------------------------------------\n");

                
                snprintf(request, MSG_SIZE, "FACULTY %d VIEW_COURSES", user_ID);
                transmitMessage(request, response);
                
                printf("%s\n", response);
                printf("\nPress Enter to continue...\n"); getchar();
                break;
            }
            case 5: { // Change password
                system("clear");
                printf("----------------------------------------\n");
                printf("Update Password");
                printf("\n");
                printf("----------------------------------------\n");

                
                char old_pwd[PASSWORD_MAX];
                char new_pwd[PASSWORD_MAX];
                
                printf("Current password: ");
                readPassword(old_pwd);
                
                printf("\nNew password: ");
                readPassword(new_pwd);
                
                snprintf(request, MSG_SIZE, "FACULTY %d CHANGE_PASSWORD %s %s", 
                         user_ID, old_pwd, new_pwd);
                transmitMessage(request, response);
                
                printf("\n[NOTIFICATION]\n");
                printf("%s", response);
                printf("\n");
                printf("Press Enter to continue...");
                getchar();
                break;
            }
            case 6: { // Logout
                authenticated = false;
                strcpy(user_role, "");
                user_ID = -1;
                printf("You have been signed out.\n");
                printf("\nPress Enter to continue...\n"); getchar();
                return; // Return to login
            }
            case 7: { // Exit
                transmitMessage("EXIT", response);
                Shutdown(0);
                break;
            }
            default:
                printf("\n[WARNING]\n");
                printf("Invalid option selected!\n");
                printf("\nPress Enter to continue...\n"); getchar();
        }
    }
}

// Login interface
void showLoginInterface() {
    while (!authenticated) {
        system("clear");
        printf("----------------------------------------\n");
        printf("Academia Portal - Login");
        printf("\n");
        printf("----------------------------------------\n");

        
        char username[USERNAME_MAX];
        char password[PASSWORD_MAX];
        char request[MSG_SIZE];
        char response[MSG_SIZE];

        printf("\nNote: Your role (Administrator, Student, or Faculty) will be\n");
        printf("determined automatically based on your login credentials.\n\n");
        
        printf("Username: ");
        scanf("%s", username);
        getchar(); 
        
        printf("Password: ");
        readPassword(password);
        
        snprintf(request, MSG_SIZE, "LOGIN %s %s", username, password);
        transmitMessage(request, response);
        
        if (strncmp(response, "LOGIN_SUCCESS", 13) == 0) {
            authenticated = true;

            strcpy(current_username, username);
            
            char role[20];
            parseResponseToken(response, role, 1);
            strcpy(user_role, role);
            
            char id_str[10];
            parseResponseToken(response, id_str, 2);
            user_ID = atoi(id_str);
            
            printf("\n[NOTIFICATION]\n");
            printf("Login successful!\n");
            printf("Press Enter to continue...");
            getchar();
        } else {
            char error_msg[MSG_SIZE];
            strcpy(error_msg, "Login failed: ");
            
            char* pos = strchr(response, ' ');
            if (pos != NULL) {
                strcat(error_msg, pos + 1);
            } else {
                strcat(error_msg, "Unknown error");
            }
            
            printf("\n[WARNING]\n");
            printf("%s", error_msg);
            printf("\n");
            printf("\nPress Enter to continue...\n"); getchar();
        }
    }
    
    if (strcmp(user_role, "ADMIN") == 0) {
        showAdminInterface();
    } else if (strcmp(user_role, "STUDENT") == 0) {
        showStudentInterface();
    } else if (strcmp(user_role, "FACULTY") == 0) {
        showTeacherInterface();
    }
}

int main() {
    // Set up signal handler
    signal(SIGINT, Shutdown);
    
    // Connect to server
    initializeConnection();
    
    // Start with login interface
    while (true) {
        showLoginInterface();
    }
    
    return 0;
}

