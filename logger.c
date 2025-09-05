#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <strings.h>
#include <netdb.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/select.h>
#include <fcntl.h>
/*

    STATUS: COMPLETE

*/

// Struct for a connection which holds the client file descriptor, state, and index in the array
typedef struct{
    int clientfd;
    int state;
    int index;
} Connection;

// Initializing array of 32 max connections
Connection connections[32];
int connectionCount = 0;
int connectionReadPositions[32];

// Function that adds a given client fd to the connections array
void addToConnections(int connectionfd)
{
    for(int i = 0; i < 32; i++)
    {
        if(connections[i].clientfd == -1)
        {
            connections[i].clientfd = connectionfd;
            connections[i].state = 1;
            connections[i].index = i;
            connectionReadPositions[i] = 0;
            connectionCount++;
            return;
        }
    }

    //Should not reach this point unless the connection list is full
    write(1, "Connection Failed\n", 19);
    write(connectionfd, "Connection Failed\n", 19);
    close(connectionfd);
}

// Function that removed a given client fd from the connections array and closes the fd
void closeConnection(int connectionfd)
{
    for(int i = 0; i < 32; i++)
    {
        if(connections[i].clientfd == connectionfd)
        {
            connections[i].clientfd = -1;
            connections[i].state = 0;
            connections[i].index = -1;
            connectionReadPositions[i] = -1;
            close(connectionfd);
            write(1, "Connection Closed\n", 18);
            return;
        }
    }
}

// Used for testing purposes within step5.c
int findIndex(int connectionfd)
{
    for(int i = 0; i < 32; i++)
    {
        if(connections[i].clientfd == connectionfd)
        {
            return connections[i].index;
        }
    }
    return -1;
}

int main()
{

    // Opening the server log file for read and write. Creates the file if it doesn't exist, truncates it upon opening, and appends all writes to the end
    int logfd;
    logfd = open("logfile.txt", O_RDWR | O_CREAT | O_TRUNC | O_APPEND, 0644);

    // Initializing the connections array
    for(int i = 0; i < 32; i++)
    {
        connections[i].clientfd = -1;
        connections[i].state = 0;
        connections[i].index = -1;
        connectionReadPositions[i] = -1;
    }

    int serverListener;
    socklen_t serverLength, clientLength;
    struct sockaddr_in server, client;

    serverListener = socket(AF_INET, SOCK_STREAM, 0);

    // Setting up server struct
    bzero(&server, sizeof(server));
    server.sin_family = (short) AF_INET;
    server.sin_addr.s_addr = htonl(INADDR_ANY);
    server.sin_port = htons(0);

    // Binding the socket to the server struct
    bind(serverListener, (struct sockaddr *)&server, sizeof(server));
    serverLength = sizeof(server);
    getsockname(serverListener, (struct sockaddr *)&server, &serverLength);
    char buf[36];
    sprintf(buf, "Assigned Server Port Number: %d\n", ntohs(server.sin_port));
    write(1, buf, sizeof(buf));

    listen(serverListener, 32);

    // Creating an fd set
    fd_set connectionList;
    int sel;
    int maxfd = 0;

    while(1)
    {

        
        // Zeroing the fd set and adding the server listener as well as stdin
        FD_ZERO(&connectionList);
        FD_SET(serverListener, &connectionList);

        maxfd = serverListener;

        for(int i = 0; i < 32; i++) //Finds the highest fd within connections and sets maxfd to that
        {
            if(connections[i].state == 1 || connections[i].state == 2)
            {
                FD_SET(connections[i].clientfd, &connectionList);
                if(connections[i].clientfd > maxfd)
                {
                    maxfd = connections[i].clientfd;
                }
            }
        }
    
        // sel should never be zero as there is no timeout
        sel = select(maxfd + 1, &connectionList, NULL, NULL, NULL);
        if(sel == 0)
        {
            perror("Select ERROR: \n");
        } 
        if(sel > 0)
        {
            if(FD_ISSET(serverListener, &connectionList)) // If the server detects a client attempting to join
            {
                clientLength = sizeof(client);
                int connection = accept(serverListener, (struct sockaddr *)&client, &clientLength);
                write(1, "Connection Accepted\n", 20);
                write(connection, "log #: ", 8);
                addToConnections(connection);
            }
            for(int i = 0; i < 32; i++) // Loops through the possible connections
            {
                if(connections[i].state == 1 || connections[i].state == 2) // If a connection is marked as connected or listing
                {
                    if(FD_ISSET(connections[i].clientfd, &connectionList)) // If the connection is set
                    {
                        int bytesRead;
                        char readBuf[128];
                        bytesRead = read(connections[i].clientfd, readBuf, sizeof(readBuf)); // Attempt to read command
                        if(bytesRead > 0)
                        {
                            // Handle list and log
                            if(readBuf[0] == 'l') //if the first letter is 'l'
                            {
                                if(readBuf[1] == 'i' && readBuf[2] == 's' && readBuf[3] == 't')
                                {
                                    write(connections[i].clientfd, "#log: listing\n", 15);
                                    connections[i].state = 2; //marks the connection as listing
                                    int readBytes = 0;
                                    char buf[128];
                                    lseek(logfd, 0, SEEK_SET); //seeks to the beginning of the log file
                                    readBytes = read(logfd, buf, sizeof(buf)); //reads in the initial block of text
                                    if(readBytes > 0) //if the text is valid, print it to the client
                                    {
                                        write(connections[i].clientfd, buf, readBytes);
                                        connectionReadPositions[i] += readBytes;
                                    }
                                    else //else if there is no text in the log file
                                    {
                                        write(connections[i].clientfd, "#log: no logs\n", 15);
                                        write(connections[i].clientfd, "log #: ", 8);
                                        connections[i].state = 1; // resets connection back to connected
                                    }
                                }
                                else if(readBuf[1] == 'o' && readBuf[2] == 'g')
                                {
                                    // Writes the text after log from the client to the log file
                                    write(connections[i].clientfd, "#log: logging\n", 15);
                                    for(int j = 4; j < bytesRead; j++)
                                    {
                                        write(logfd, &readBuf[j], 1);
                                    }
                                    write(connections[i].clientfd, "log #: ", 8);
                                }
                            } else if (bytesRead == 2 && connections[i].state == 2) { // else if the user hits enter without any input while listing
                                
                                // seeks the logfd to the recorded read position of the connection and read in the next 128 byte chunk
                                lseek(logfd, connectionReadPositions[i], SEEK_SET);
                                int readBytes = 0;
                                char buf[128];
                                readBytes = read(logfd, buf, sizeof(buf));
                                if(readBytes > 0) // if there is valid text
                                {
                                    write(connections[i].clientfd, "#log: listing more\n", 20);
                                    write(connections[i].clientfd, buf, readBytes);
                                    connectionReadPositions[i] += readBytes;
                                }
                                else // else if read detect EoF
                                {
                                    write(connections[i].clientfd, "#log: end of log\n", 18);
                                    write(connections[i].clientfd, "log #: ", 8);
                                    connections[i].state = 1;
                                    connectionReadPositions[i] = 0;
                                }
                            } else { //else if the command is unrecognized
                                write(connections[i].clientfd, "#log: Command not recognized\n", 30);
                                write(connections[i].clientfd, "log #: ", 8);
                            }
                            
                        }
                        else
                        {
                            closeConnection(connections[i].clientfd); // Close the connection if the client return EoF
                        }
                    }
                }
            }
        }
    }

    

    

}
