#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <signal.h>

typedef struct {
    int port;
    int max_connections;
    char* document_root;
} Settings;

typedef struct {
    int client_socket;
    Settings* settings;
} ClientData;

Settings server_settings = {
    .port = 8080,
    .max_connections = 100,
    .document_root = "./public"
};

int server_socket;
volatile int server_running = 1;

void handle_signal(int sig) {
    printf("\nShutting down server...\n");
    server_running = 0;
    close(server_socket);
    exit(0);
}

void send_response(int client_socket, const char* status, const char* content_type, const char* body) {
    char header[1024];
    snprintf(header, sizeof(header),
        "HTTP/1.1 %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n"
        "\r\n",
        status, content_type, strlen(body));
    
    send(client_socket, header, strlen(header), 0);
    send(client_socket, body, strlen(body), 0);
}

void send_404(int client_socket) {
    const char* body = "<html><body><h1>404 Not Found</h1></body></html>";
    send_response(client_socket, "404 Not Found", "text/html", body);
}

void send_file(int client_socket, const char* filepath) {
    FILE* file = fopen(filepath, "r");
    if (!file) {
        send_404(client_socket);
        return;
    }
    
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);
    
    char* content = malloc(file_size + 1);
    fread(content, 1, file_size, file);
    content[file_size] = '\0';
    
    const char* content_type = "text/html";
    if (strstr(filepath, ".css")) content_type = "text/css";
    else if (strstr(filepath, ".js")) content_type = "application/javascript";
    else if (strstr(filepath, ".png")) content_type = "image/png";
    else if (strstr(filepath, ".jpg") || strstr(filepath, ".jpeg")) content_type = "image/jpeg";
    
    send_response(client_socket, "200 OK", content_type, content);
    
    free(content);
    fclose(file);
}

void* handle_client(void* arg) {
    ClientData* client_data = (ClientData*)arg;
    int client_socket = client_data->client_socket;
    Settings* settings = client_data->settings;
    
    char buffer[4096];
    ssize_t bytes_received = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
    
    if (bytes_received > 0) {
        buffer[bytes_received] = '\0';
        
        char method[16], path[256], version[16];
        sscanf(buffer, "%s %s %s", method, path, version);
        
        printf("Request: %s %s\n", method, path);
        
        if (strcmp(method, "GET") == 0) {
            char filepath[512];
            if (strcmp(path, "/") == 0) {
                snprintf(filepath, sizeof(filepath), "%s/index.html", settings->document_root);
            } else {
                snprintf(filepath, sizeof(filepath), "%s%s", settings->document_root, path);
            }
            
            send_file(client_socket, filepath);
        } else {
            const char* body = "<html><body><h1>405 Method Not Allowed</h1></body></html>";
            send_response(client_socket, "405 Method Not Allowed", "text/html", body);
        }
    }
    
    close(client_socket);
    free(client_data);
    return NULL;
}

int main() {
    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);
    
    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket == -1) {
        perror("Socket creation failed");
        return 1;
    }
    
    int opt = 1;
    if (setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt failed");
        close(server_socket);
        return 1;
    }
    
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(server_settings.port);
    
    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        close(server_socket);
        return 1;
    }
    
    if (listen(server_socket, server_settings.max_connections) < 0) {
        perror("Listen failed");
        close(server_socket);
        return 1;
    }
    
    printf("HTTP server started on port %d\n", server_settings.port);
    printf("Document root: %s\n", server_settings.document_root);
    printf("Max connections: %d\n", server_settings.max_connections);
    
    while (server_running) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        
        int client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &client_len);
        if (client_socket < 0) {
            if (server_running) {
                perror("Accept failed");
            }
            continue;
        }
        
        ClientData* client_data = malloc(sizeof(ClientData));
        client_data->client_socket = client_socket;
        client_data->settings = &server_settings;
        
        pthread_t thread;
        if (pthread_create(&thread, NULL, handle_client, client_data) != 0) {
            perror("Thread creation failed");
            close(client_socket);
            free(client_data);
            continue;
        }
        
        pthread_detach(thread);
    }
    
    close(server_socket);
    return 0;
}
