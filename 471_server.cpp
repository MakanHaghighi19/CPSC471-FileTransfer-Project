#include <iostream>
#include <string>
#include <fstream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <dirent.h>
#include <cerrno>
#include <sstream>

#define MAX_BUFFER_SIZE 16384

using namespace std;

void sendFile(int clientSocket, const string& filename) {
    ifstream file(filename, ios::binary);
    if (!file) {
        cout << "Error: File not found." << endl;
        return;
    }

    file.seekg(0, ios::end);
    int fileSize = file.tellg();
    file.seekg(0, ios::beg);

    send(clientSocket, (char*)&fileSize, sizeof(fileSize), 0);

    char buffer[MAX_BUFFER_SIZE];
    int bytesRead, totalBytesSent = 0;
    while ((bytesRead = file.readsome(buffer, sizeof(buffer))) > 0) {
        int bytesSent = send(clientSocket, buffer, bytesRead, 0);
        if (bytesSent < bytesRead) {
            cerr << "Error: Not all bytes sent!" << endl;
            break;
        }
        totalBytesSent += bytesSent;
    }

    file.close();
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
            cerr << "Error: File not received." << endl;
            break;
        }
        file.write(buffer, bytesReceived);
        totalBytesReceived += bytesReceived;
    }

    file.close();
    cout << "File received and saved as: " << newFilename << endl;
    cout << "Total bytes received: " << totalBytesReceived << endl;
}

string listFiles() {
    string fileList;
    DIR* dir;
    dirent* ent;

    if ((dir = opendir(".")) != nullptr) {
        while ((ent = readdir(dir)) != nullptr) {
            if (ent->d_type == DT_REG) {
                fileList += ent->d_name;
                fileList += '\n';
            }
        }
        closedir(dir);
    }

    return fileList;
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <port>" << endl;
        return 1;
    }

    int port = atoi(argv[1]);
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket == -1) {
        cerr << "Error: Socket creation failed." << endl;
        return 1;
    }

    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == -1) {
        cerr << "Error: Binding failed." << endl;
        return 1;
    }

    if (listen(serverSocket, 5) == -1) {
        cerr << "Error: Listening failed." << endl;
        return 1;
    }

    cout << "Server is listening on port " << port << endl;

    while (true) {
        int clientSocket;
        sockaddr_in clientAddr;
        socklen_t clientAddrSize = sizeof(clientAddr);

        clientSocket = accept(serverSocket, (struct sockaddr*)&clientAddr, &clientAddrSize);
        if (clientSocket == -1) {
            cerr << "Error: Accepting connection failed." << endl;
            continue;
        }

        cout << "Client connected." << endl;
        bool running = true;

        while (running) {
            char buffer[MAX_BUFFER_SIZE] = {};
            int bytesReceived = recv(clientSocket, buffer, MAX_BUFFER_SIZE, 0);
            if (bytesReceived <= 0) {
                cout << "Connection closed by client." << endl;
                break;
            }

            string command(buffer, bytesReceived); // Construct string with actual bytes received

            if (command.rfind("GET", 0) == 0) {
                string filename = command.substr(4); // Extract filename from command
                sendFile(clientSocket, filename); // Send file to the client
            } else if (command.rfind("PUT", 0) == 0) {
                string filename = command.substr(4); // Extract filename from command
                cout << "Receiving file: " << filename << endl;
                receiveFile(clientSocket, filename); // Receive file from the client
            } else if (command == "LS") {
                string fileList = listFiles();
                send(clientSocket, fileList.c_str(), fileList.length(), 0); // Send file list to client
            } else if (command == "QUIT") {
                cout << "Quit command received, shutting down server." << endl;
                running = false;
            } else {
                cout << "Invalid command received." << endl;
            }
        }

        close(clientSocket);
        if (!running) {
            break;
        }
    }

    cout << "Server is shutting down." << endl;
    close(serverSocket);
    return 0;
}
