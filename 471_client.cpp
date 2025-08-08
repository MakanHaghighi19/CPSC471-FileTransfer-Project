#include <iostream>
#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sstream>
#include <cerrno>
#include <cstring>
#include <fstream>


#define MAX_BUFFER_SIZE 16384

using namespace std;

void sendFile(int serverSocket, const string& filename) {
    ifstream file(filename, ios::binary);
     if (!file) {
        cout << "Error: File not found." << endl;
        return;
    }

    // Get file size
    file.seekg(0, ios::end);
    int fileSize = file.tellg();
    file.seekg(0, ios::beg);  // reset position

    // Send file size first
    send(serverSocket, (char*)&fileSize, sizeof(fileSize), 0);

    char buffer[MAX_BUFFER_SIZE];
    int totalBytesSent = 0;
    while (!file.eof()) {
        file.read(buffer, sizeof(buffer));
        int bytesRead = file.gcount();
        int sentBytes = send(serverSocket, buffer, bytesRead, 0);
        if (sentBytes < 0) {
            cerr << "Failed to send file data: " << strerror(errno) << endl;
            break;  // Error sending data, exit loop
        }
        totalBytesSent += sentBytes;
    }

    file.close();  // Close file after sending
    cout << "SUCCESS: File sent." << endl;
    cout << "Total bytes sent: " << totalBytesSent << endl;
}


void receiveFile(int socket, const string& filename) {
    string newFilename = filename;
    int count = 1;
    
    while (ifstream(newFilename)) {
        // File with the same name exists, append (1), (2), (3), ... until a unique name is found
        stringstream ss;
        ss << "(" << count << ")";
        string suffix = ss.str();
        
        size_t dotIndex = newFilename.find_last_of('.');
        if (dotIndex != string::npos) {
            newFilename.insert(dotIndex, suffix);
        } else {
            newFilename += suffix;
        }
        
        count++;
    }

    ofstream file(newFilename, ios::binary | ios::trunc);
    if (!file) {
        cerr << "Error: Cannot open file." << endl;
        return;
    }

    int fileSize;
    recv(socket, (char*)&fileSize, sizeof(fileSize), 0);

    char buffer[MAX_BUFFER_SIZE];
    int totalBytesReceived = 0;
    while (totalBytesReceived < fileSize) {
        int bytesReceived = recv(socket, buffer, MAX_BUFFER_SIZE, 0);
        if (bytesReceived <= 0) {
            cerr << "Error: Connection closed unexpectedly." << endl;
            break;
        }
        file.write(buffer, bytesReceived);
        totalBytesReceived += bytesReceived;
    }

    file.close();
    cout << "File received and saved as: " << newFilename << endl;
    cout << "Total bytes received: " << totalBytesReceived << endl;
}



int main(int argc, char *argv[]) {
    if (argc != 3) {
        cout << "Usage: " << argv[0] << " <server IP> <port>" << endl;
        return 1;
    }

    string serverIP = argv[1];
    int port = atoi(argv[2]);
    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (clientSocket == -1) {
        cerr << "Error: Socket creation failed." << endl;
        return 1;
    }

    struct sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    inet_pton(AF_INET, serverIP.c_str(), &serverAddr.sin_addr);

    if (connect(clientSocket, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) == -1) {
        cerr << "Error: Connection failed." << endl;
        return 1;
    }

    cout << "Connected to server." << endl;

    bool running = true;

    while (running) {
        cout << "Enter command (GET/PUT/LS/QUIT): ";
        string command;
        cin >> command;

    if (command == "GET") {
        string filename;
        cout << "Enter filename to get: ";
        cin >> filename;
        string getCommand = "GET " + filename;
        send(clientSocket, getCommand.c_str(), getCommand.size(), 0);
        receiveFile(clientSocket, filename); // Receive file from the server
            
    } else if (command == "PUT") {
            cout << "Enter filename: ";
            string filename;
            cin >> filename;
            string putCommand = "PUT " + filename;
            send(clientSocket, putCommand.c_str(), putCommand.size(), 0);
            sendFile(clientSocket, filename); // Send file to the server
    } else if (command == "LS") {
            send(clientSocket, command.c_str(), command.size(), 0);
            char buffer[MAX_BUFFER_SIZE];
            int bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
            if (bytesReceived <= 0) {
                cout << "Error: Failed to receive file list." << endl;
            } else {
                cout << "Files in server directory:\n" << buffer << endl;
            }
    } else if (command == "QUIT") {
            send(clientSocket, command.c_str(), command.size(), 0);
            cout << "Quitting..." << endl;
            running = false; // Set running to false to exit the loop and close the client
        } else {
            cout << "Invalid command." << endl;
        }
    }

    close(clientSocket);
    cout << "Client is shut down." << endl;
    return 0;
}