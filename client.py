from enum import Enum
import threading
import argparse
import socket
import os
import zeep

class client:

    # ========== TYPES ========== 
    class RC(Enum):
        OK = 0
        ERROR = 1
        USER_ERROR = 2

    #  ========== ATTRIBUTES ==========
    _server = None
    _port = -1
    _running = True
    _username = None
    _system_users = []
    _local_files = []

    # ========== SYSTEM METHODS ==========
    @staticmethod
    def find_free_port(port=1024, max_port=65535):
        """
        Find a free port to bind the server to.
        :param port: The starting port to check.
        :param max_port: The maximum port to check.
        :return: A free port number.
        """
        while port <= max_port:
            with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
                try:
                    s.bind(('', port))
                    return port
                
                except OSError:
                    port += 1

        raise RuntimeError("No free ports available in the specified range.")

    @staticmethod
    def listen_thread(ServerSocket):
        """
        Thread function to listen for incoming connections from other users.
        :param ServerSocket: The server socket to listen on.
        """
        # Timeout to avoid blocking indefinitely
        ServerSocket.settimeout(1.0)

        # Listen for incoming connections; backlog queue set to 5 for testing purposes (might change)
        ServerSocket.listen(5)

        # Set running to True to indicate that the client is running
        client._running = True

        # Loop to accept incoming connections and handle different types of requests
        while client._running:
            try:
                # Accept incoming connection
                conn, user_addr = ServerSocket.accept()

                # Wait for the user to send a request
                service = ""
                while True:
                    msg = conn.recv(1)

                    if msg == b'\0':
                        break

                    service += msg.decode()

                # Confirm the service requested by the user
                if service == "GET_FILE":
                    # Receive the filename requested by the user
                    filename = ""

                    while True:
                        msg = conn.recv(1)

                        if msg == b'\0':
                            break

                        filename += msg.decode()

                    # Search for requested file in local files
                    file_path = ".local_files/" + filename

                    if os.path.exists(file_path):
                        res = 0     # file found

                    else:
                        res = 1     # file not found

                else:
                    res = 2    # Error: invalid service requested

                # Return the result of the request to the user
                conn.sendall(str(res).encode())

                # Send content of the file if it was found
                if res == 0:
                    with open(file_path, 'r') as file:      # Currently considering only text files; might change
                        file_content = file.read()

                    # Add a null terminator to the end of the file content
                    file_content += '\0'

                    # Send the file content to the user
                    conn.sendall(file_content.encode())

            except socket.timeout:
                # Timeout, pass and check status of client._running
                pass

            finally:
                # Close the connection to the user if one was established
                if 'conn' in locals():
                    conn.close()

        # Close the server socket when the client is no longer running
        ServerSocket.close()

    @staticmethod
    def stop_listen_thread():
        """
        Stop the listening thread by setting the running flag to False.
        """
        client._running = False

    @staticmethod
    def ws_client():
        """
        Create a SOAP client to obtain the date and time from the server.
        :return: The date and time obtained from the server.
        """
        wsdl_url = f'http://{client._server}:{client._port}/?wsdl'
        soap = zeep.Client(wsdl=wsdl_url)
        return soap.service.obtain_date_and_time()

    @staticmethod
    def register(user):
        """
        Register a user with the server.
        :param user: The username to register.
        :return: The result code of the registration attempt.
        """
        # Make sure user has a valid size
        if len(user) > 256:     # Username max size is set to 256 bytes
            print("c> REGISTER FAIL, USERNAME TOO LONG")
            return client.RC.USER_ERROR

        try:
            # Create a socket and connect to the server
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            server_address = (client._server, client._port)
            sock.connect(server_address)

            # Send the REGISTER command to the server
            sock.sendall(b'REGISTER\0')

            # Send command log to the server
            sock.sendall(client.ws_client().encode() + b'\0')

            # Send the username to the server
            sock.sendall(user.encode() + b'\0')

            # Receive the result code from the server and decode it to an integer
            res = int(sock.recv(1).decode())

            # Return the result code to indicate success or failure of the registration attempt
            if res == 0:
                print("c> REGISTER OK")
                return client.RC.OK
            
            elif res == 1:
                print("c> REGISTER FAIL, USERNAME ALREADY EXISTS")
                return client.RC.USER_ERROR
            
            else:
                print("c> REGISTER FAIL, SERVER ERROR")
                return client.RC.ERROR

        # In case of a socket error, print an error message and return an error code
        except socket.error as se:
            print(f"c> REGISTER FAIL, SOCKET ERROR: {se}")
            return client.RC.ERROR

        # In case of an unexpected error, print an error message and return an error code
        except Exception as e:
            print(f"c> REGISTER FAIL, UNEXPECTED ERROR: {e}")
            return client.RC.ERROR

        # Finally, close the socket
        finally:
            sock.close()

    @staticmethod
    def unregister(user):
        """
        Unregister a user from the server.
        :param user: The username to unregister.
        :return: The result code of the unregistration attempt.
        """
        try:
            # Create a socket and connect to the server
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            server_address = (client._server, client._port)
            sock.connect(server_address)

            # Send the UNREGISTER command to the server
            sock.sendall(b'UNREGISTER\0')

            # Send command log to the server
            sock.sendall(client.ws_client().encode() + b'\0')

            # Send the username to the server
            sock.sendall(user.encode() + b'\0')

            # Receive the result code from the server and decode it to an integer
            res = int(sock.recv(1).decode())

            # Return the result code to indicate success or failure of the unregistration attempt
            if res == 0:
                print("c> UNREGISTER OK")

                # Update client username if the unregistered user is the current client user
                if user == client._username:
                    client._username = None
                
                return client.RC.OK
            
            elif res == 1:
                print("c> UNREGISTER FAIL, USERNAME DOES NOT EXIST")
                return client.RC.USER_ERROR
            
            else:
                print("c> UNREGISTER FAIL, SERVER ERROR")
                return client.RC.ERROR

        # In case of a socket error, print an error message and return an error code
        except socket.error as se:
            print(f"c> UNREGISTER FAIL, SOCKET ERROR: {se}")
            return client.RC.ERROR

        # In case of an unexpected error, print an error message and return an error code
        except Exception as e:
            print(f"c> UNREGISTER FAIL, UNEXPECTED ERROR: {e}")
            return client.RC.ERROR

        # Finally, close the socket
        finally:
            sock.close()

    @staticmethod
    def connect(user):
        """
        Connect a user to the server. Also sets up the user to listen for incoming connections from other users.
        :param user: The username to connect.
        :return: The result code of the connection attempt.
        """
        # Make sure user has a valid size
        if (len(user) > 256):     # Username max size is set to 256 bytes
            print("c> CONNECT FAIL, USERNAME TOO LONG")
            return client.RC.USER_ERROR

        # Make sure the user is not already connected
        if client._username is not None:
            print("c> CONNECT FAIL, USER ALREADY CONNECTED")
            return client.RC.USER_ERROR

        try:
            # Find a free port for the client to connect to the server
            client._port = client.find_free_port()

            # Set up a server socket to listen for incoming connections from other users
            ServerSocket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            ServerSocket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)      # Reuse a local address and port to avoid an error if the socket is in TIME_WAIT state

            # Bind the server socket to the free port
            ServerSocket.bind(('localhost', client._port))      # Accepting connections from localhost only for testing purposes; might change

            # Launch a thread to listen for incoming connections from other users
            listen_thread = threading.Thread(target=client.listen_thread, args=(ServerSocket,))
            listen_thread.start()

            # Create another socket and connect to the server
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            server_address = (client._server, client._port)
            sock.connect(server_address)

            # Send the CONNECT command to the server
            sock.sendall(b'CONNECT\0')

            # Send command log to the server
            sock.sendall(client.ws_client().encode() + b'\0')

            # Send the username to the server
            sock.sendall(user.encode() + b'\0')

            # Send client address to the server
            sock.sendall(ServerSocket.getsockname()[0].encode() + b'\0')

            # Send client port to the server
            sock.sendall(str(client._port).encode() + b'\0')

            # Receive the result code from the server and decode it to an integer
            res = int(sock.recv(1).decode())

            # Return the result code to indicate success or failure of the connection attempt
            if res == 0:
                print("c> CONNECT OK")
                client._username = user
                return client.RC.OK
            
            elif res == 1:
                print("c> CONNECT FAIL, USERNAME DOES NOT EXIST")

                # Stop the listening thread if the connection attempt fails 
                client.stop_listen_thread()

                return client.RC.USER_ERROR
            
            else:
                print("c> CONNECT FAIL, SERVER ERROR")

                # Stop the listening thread if the connection attempt fails 
                client.stop_listen_thread()
                
                return client.RC.ERROR

        # In case of a socket error, print an error message and return an error code
        except socket.error as se:
            print(f"c> CONNECT FAIL, SOCKET ERROR: {se}")
            return client.RC.ERROR

        # In case of an unexpected error, print an error message and return an error code
        except Exception as e:
            print(f"c> CONNECT FAIL, UNEXPECTED ERROR: {e}")
            return client.RC.ERROR

        # Finally, close the socket
        finally:
            sock.close()

    @staticmethod
    def disconnect(user):
        """
        Disconnect a user from the server. Also stops the user from listening for incoming connections from other users.
        :param user: The username to disconnect.
        :return: The result code of the disconnection attempt.
        """
        # Make sure user has a valid size
        if len(user) > 256:     # Username max size is set to 256 bytes
            print("c> DISCONNECT FAIL, USERNAME TOO LONG")
            return client.RC.USER_ERROR

        # Make sure the user is connected
        if client._username is None:
            print("c> DISCONNECT FAIL, USER NOT CONNECTED")
            return client.RC.USER_ERROR

        # Make sure the user is trying to disconnect themselves
        if user != client._username:
            print("c> DISCONNECT FAIL, USERNAME DOES NOT MATCH CONNECTED USER")
            return client.RC.USER_ERROR

        try:
            # Create a socket and connect to the server
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            server_address = (client._server, client._port)
            sock.connect(server_address)

            # Send the DISCONNECT command to the server
            sock.sendall(b'DISCONNECT\0')

            # Send command log to the server
            sock.sendall(client.ws_client().encode() + b'\0')

            # Send the username to the server
            sock.sendall(user.encode() + b'\0')

            # Receive the result code from the server and decode it to an integer
            res = int(sock.recv(1).decode())

            # Return the result code to indicate success or failure of the disconnection attempt
            if res == 0:
                print("c> DISCONNECT OK")

                # Stop the listening thread if the disconnection attempt is successful 
                client.stop_listen_thread()

                # Update client username to None since the user is now disconnected
                client._username = None
                
                return client.RC.OK
            
            elif res == 1:
                print("c> DISCONNECT FAIL, USERNAME DOES NOT EXIST")
                return client.RC.USER_ERROR
            
            else:
                print("c> DISCONNECT FAIL, SERVER ERROR")
                return client.RC.ERROR

        # In case of a socket error, print an error message and return an error code
        except socket.error as se:
            print(f"c> DISCONNECT FAIL, SOCKET ERROR: {se}")
            return client.RC.ERROR

        # In case of an unexpected error, print an error message and return an error code
        except Exception as e:
            print(f"c> DISCONNECT FAIL, UNEXPECTED ERROR: {e}")

        # Finally, close the socket
        finally:
            sock.close()

    @staticmethod
    def publish(file_name, description):
        """
        Publish a file to the server.
        :param file_name: The name of the file to publish.
        :param description: The description of the file to publish.
        :return: The result code of the publish attempt.
        """
        # Make sure file_name has a valid size
        if len(file_name) > 256:     # Filename max size is set to 256 bytes
            print("c> PUBLISH FAIL, FILENAME TOO LONG")
            return client.RC.USER_ERROR

        # Make sure description has a valid size
        if len(description) > 256:     # Description max size is set to 256 bytes
            print("c> PUBLISH FAIL, DESCRIPTION TOO LONG")
            return client.RC.USER_ERROR

        # Make sure the user is connected
        if client._username is None:
            print("c> PUBLISH FAIL, USER NOT CONNECTED")
            return client.RC.USER_ERROR

        try:
            # Create a socket and connect to the server
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            server_address = (client._server, client._port)
            sock.connect(server_address)

            # Send the PUBLISH command to the server
            sock.sendall(b'PUBLISH\0')

            # Send command log to the server
            sock.sendall(client.ws_client().encode() + b'\0')

            # Send the username to the server
            sock.sendall(client._username.encode() + b'\0')

            # Send the filename to the server
            sock.sendall(file_name.encode() + b'\0')

            # Send the description to the server
            sock.sendall(description.encode() + b'\0')

            # Receive the result code from the server and decode it to an integer
            res = int(sock.recv(1).decode())

            # Return the result code to indicate success or failure of the publish attempt
            if res == 0:
                print("c> PUBLISH OK")

                # Create a local file to store the published file if it doesn't exist
                if not os.path.exists(".local_files"):      # Create a directory to store local files if it doesn't exist
                    os.makedirs(".local_files") 

                if not os.path.exists(f".local_files/{file_name}"):
                    with open(f".local_files/{file_name}", 'w') as file:     # Create an empty file if it doesn't exist; might change to include writing file content in the future
                        file.write("")     

                return client.RC.OK

            elif res == 1:
                print("c> PUBLISH FAIL, USER DOES NOT EXIST")
                return client.RC.USER_ERROR

            elif res == 2:
                print("c> PUBLISH FAIL, USER IS NOT CONNECTED")
                return client.RC.USER_ERROR

            elif res == 3:
                print("c> PUBLISH FAIL, FILE ALREADY EXISTS")
                return client.RC.USER_ERROR

            else:
                print("c> PUBLISH FAIL, SERVER ERROR")
                return client.RC.ERROR

        # In case of a socket error, print an error message and return an error code
        except socket.error as se:
            print(f"c> PUBLISH FAIL, SOCKET ERROR: {se}")
            return client.RC.ERROR

        # In case of an unexpected error, print an error message and return an error code
        except Exception as e:
            print(f"c> PUBLISH FAIL, UNEXPECTED ERROR: {e}")
            return client.RC.ERROR

        # Finally, close the socket
        finally:
            sock.close()

    @staticmethod
    def delete(file_name):
        """
        Delete a file from the server. Does not delete files from the Local directory, only the published file on the server.
        :param file_name: The name of the file to delete.
        :return: The result code of the delete attempt.
        """
        # Make sure file_name has a valid size
        if len(file_name) > 256:     # Filename max size is set to 256 bytes
            print("c> DELETE FAIL, FILENAME TOO LONG")
            return client.RC.USER_ERROR

        # Make sure the user is connected
        if client._username is None:
            print("c> DELETE FAIL, USER NOT CONNECTED")
            return client.RC.USER_ERROR

        try:
            # Create a socket and connect to the server
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            server_address = (client._server, client._port)
            sock.connect(server_address)

            # Send the DELETE command to the server
            sock.sendall(b'DELETE\0')

            # Send command log to the server
            sock.sendall(client.ws_client().encode() + b'\0')

            # Send the username to the server
            sock.sendall(client._username.encode() + b'\0')

            # Send the filename to the server
            sock.sendall(file_name.encode() + b'\0')

            # Receive the result code from the server and decode it to an integer
            res = int(sock.recv(1).decode())

            # Return the result code to indicate success or failure of the delete attempt
            if res == 0:
                print("c> DELETE OK")
                return client.RC.OK

            elif res == 1:
                print("c> DELETE FAIL, USER DOES NOT EXIST")
                return client.RC.USER_ERROR

            elif res == 2:
                print("c> DELETE FAIL, USER IS NOT CONNECTED")
                return client.RC.USER_ERROR

            elif res == 3:
                print("c> DELETE FAIL, FILE DOES NOT EXIST")
                return client.RC.USER_ERROR

            else:
                print("c> DELETE FAIL, SERVER ERROR")
                return client.RC.ERROR

        # In case of a socket error, print an error message and return an error code
        except socket.error as se:
            print(f"c> DELETE FAIL, SOCKET ERROR: {se}")
            return client.RC.ERROR

        # In case of an unexpected error, print an error message and return an error code
        except Exception as e:
            print(f"c> DELETE FAIL, UNEXPECTED ERROR: {e}")
            return client.RC.ERROR

        # Finally, close the socket
        finally:
            sock.close()

    #TODO: Fix the list_users function to return the list of users obtained from the server as well as update the local system users list. This will ensure that GET_FILE requests can be accurate and not rely on potentially outdated information.
    @staticmethod
    def list_users():
        """
        List all users registered on the server.
        :return: The result code of the list users attempt.
        """
        # Make sure the user is connected
        if client._username is None:
            print("c> LIST USERS FAIL, USER NOT CONNECTED")
            return client.RC.USER_ERROR

        try:
            # Create a socket and connect to the server
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            server_address = (client._server, client._port)
            sock.connect(server_address)

            # Send the LIST_USERS command to the server
            sock.sendall(b'LIST_USERS\0')

            # Send command log to the server
            sock.sendall(client.ws_client().encode() + b'\0')

            # Send the username to the server
            sock.sendall(client._username.encode() + b'\0')

            # Receive the result code from the server and decode it to an integer
            res = int(sock.recv(1).decode())

            # Return the result code to indicate success or failure of the list users attempt
            if res == 0:
                print("c> LIST USERS OK")

                # Receive the number of users from the server and decode it to an integer
                num_users = int(sock.recv(1).decode())

                # Iterate through the number of users and store each user from the server
                for n in range(num_users):
                    # Create a temporary dictionary to store the user data
                    user_data = {'username': "", 'address': "", 'port': ""}

                    # Read username and store it
                    while True:
                        msg = sock.recv(1)

                        if msg == b'\0':
                            break

                        user_data['username'] += msg.decode()

                    # Read the ip address and store it
                    while True:
                        msg = sock.recv(1)

                        if msg == b'\0':
                            break

                        user_data['address'] += msg.decode()

                    # Read the port and store it
                    while True:
                        msg = sock.recv(1)

                        if msg == b'\0':
                            break

                        user_data['port'] += msg.decode()

                    # Append the user data to the system users list to use later for GET_FILE requests. Consider returning user list as well so GET_FILE requests can be actually accurate and not rely on the local system users list which might be outdated. This is a TODO for future implementation.
                    client._system_users.append(user_data)

                    # TODO: Update system users list in case of a user disconnecting or unregistering after being listed and stored in local system.

                # Print the list of users obtained from the server
                print("c> LIST USERS:")
                for user in client._system_users:
                    print(f"c> USERNAME: {user['username']}, ADDRESS: {user['address']}, PORT: {user['port']}")

                return client.RC.OK

            elif res == 1:
                print("c> LIST USERS FAIL, USER DOES NOT EXIST")
                return client.RC.USER_ERROR

            elif res == 2:
                print("c> LIST USERS FAIL, USER IS NOT CONNECTED")
                return client.RC.USER_ERROR

            else:
                print("c> LIST USERS FAIL, SERVER ERROR")
                return client.RC.ERROR

        # In case of a socket error, print an error message and return an error code
        except socket.error as se:
            print(f"c> LIST USERS FAIL, SOCKET ERROR: {se}")
            return client.RC.ERROR

        # In case of an unexpected error, print an error message and return an error code
        except Exception as e:
            print(f"c> LIST USERS FAIL, UNEXPECTED ERROR: {e}")
            return client.RC.ERROR

        # Finally, close the socket
        finally:
            sock.close()

    @staticmethod
    def list_content(user):
        """
        List all content published by a specific user on the server.
        :param user: The username whose content to list.
        :return: The result code of the list content attempt.
        """
        # Make sure user has a valid size
        if len(user) > 256:     # Username max size is set to 256 bytes
            print("c> LIST CONTENT FAIL, USERNAME TOO LONG")
            return client.RC.USER_ERROR

        # Make sure the user is connected
        if client._username is None:
            print("c> LIST CONTENT FAIL, USER NOT CONNECTED")
            return client.RC.USER_ERROR

        try:
            # Create a socket and connect to the server
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            server_address = (client._server, client._port)
            sock.connect(server_address)

            # Send the LIST_CONTENT command to the server
            sock.sendall(b'LIST_CONTENT\0')

            # Send command log to the server
            sock.sendall(client.ws_client().encode() + b'\0')

            # Send the username to the server
            sock.sendall(client._username.encode() + b'\0')

            # Send the target username whose files to list to the server
            sock.sendall(user.encode() + b'\0')

            # Receive the result code from the server and decode it to an integer
            res = int(sock.recv(1).decode())

            # Return the result code to indicate success or failure of the list content attempt
            if res == 0:
                print("c> LIST CONTENT OK")

                # Receive the number of files from the server and decode it to an integer
                num_files = int(sock.recv(1).decode())

                # Iterate through the number of files and store each file from the server
                for n in range(num_files):
                    # Create a temporary dictionary to store the file data
                    file_data = ["", ""]    # [filename, description]

                    # Read user content and print it
                    for i in range(len(file_data)):
                        while True:
                            msg = sock.recv(1)

                            if msg == b'\0':
                                break

                            file_data[i] += msg.decode()

                    # Print the current file data obtained from the server
                    print(f"\t {file_data[0]} - '{file_data[1]}'")

                return client.RC.OK

            elif res == 1:
                print("c> LIST CONTENT FAIL, USER DOES NOT EXIST")
                return client.RC.USER_ERROR

            elif res == 2:
                print("c> LIST CONTENT FAIL, USER IS NOT CONNECTED")
                return client.RC.USER_ERROR

            elif res == 3:
                print("c> LIST CONTENT FAIL, TARGET USER DOES NOT EXIST")
                return client.RC.USER_ERROR

            else:
                print("c> LIST CONTENT FAIL, SERVER ERROR")
                return client.RC.ERROR

        # In case of a socket error, print an error message and return an error code
        except socket.error as se:
            print(f"c> LIST CONTENT FAIL, SOCKET ERROR: {se}")
            return client.RC.ERROR

        # In case of an unexpected error, print an error message and return an error code
        except Exception as e:
            print(f"c> LIST CONTENT FAIL, UNEXPECTED ERROR: {e}")
            return client.RC.ERROR

        # Finally, close the socket
        finally:
            sock.close()

    #TODO: Implement the get_file function to retrieve the address and port of the target user from the server instead of relying on the local system users list which might be outdated. This will ensure that GET_FILE requests can be accurate and not rely on potentially outdated information.
    @staticmethod
    def get_file(target_user, target_file, save_as):
        """
        Get a file from another user on the server. We get the file from the target user directly, not from the server.
        :param target_user: The username of the user whose file to get.
        :param target_file: The name of the file to get.
        :param save_as: The name to save the file as locally.
        :return: The result code of the get file attempt.
        """
        # Make sure target_user has a valid size
        if len(target_user) > 256:     # Username max size is set to 256 bytes
            print("c> GET FILE FAIL, TARGET USERNAME TOO LONG")
            return client.RC.USER_ERROR

        # Make sure target_file has a valid size
        if len(target_file) > 256:     # Filename max size is set to 256 bytes
            print("c> GET FILE FAIL, TARGET FILENAME TOO LONG")
            return client.RC.USER_ERROR

        # Make sure save_as has a valid size
        if len(save_as) > 256:     # Filename max size is set to 256 bytes
            print("c> GET FILE FAIL, SAVE AS FILENAME TOO LONG")
            return client.RC.USER_ERROR

        # Make sure the user is connected
        if client._username is None:
            print("c> GET FILE FAIL, USER NOT CONNECTED")
            return client.RC.USER_ERROR

        try:
            # Find the target user in the system users list to get their address and port
            target_user_data = next((user for user in client._system_users if user['username'] == target_user), None)

            # If the target user is not found, return an error
            if target_user_data is None:
                print("c> GET FILE FAIL, TARGET USER NOT FOUND")
                return client.RC.USER_ERROR

            # Create a socket and connect to the target user's address and port
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            server_address = (target_user_data['address'], int(target_user_data['port']))
            sock.connect(server_address)

            # Send the GET_FILE command to the target user
            sock.sendall(b'GET_FILE\0')

            # Send the filename to the target user
            sock.sendall(target_file.encode() + b'\0')

            # Receive the result code from the target user and decode it to an integer
            res = int(sock.recv(1).decode())

            # Return the result code to indicate success or failure of the get file attempt
            if res == 0:
                print("c> GET FILE OK")

                # Receive the file content from the target user
                file_content = ""
                while True:
                    msg = sock.recv(1)

                    if msg == b'\0':
                        break

                    file_content += msg.decode()

                # Save the received file content locally with the specified save_as name
                with open(f".local_files/{save_as}", 'w') as file:
                    file.write(file_content)

                return client.RC.OK

            elif res == 1:
                print("c> GET FILE FAIL, FILE NOT FOUND")
                return client.RC.USER_ERROR

            else:
                print("c> GET FILE FAIL, TARGET USER ERROR")
                return client.RC.ERROR

        # In case of a socket error, print an error message and return an error code
        except socket.error as se:
            print(f"c> GET FILE FAIL, SOCKET ERROR: {se}")
            return client.RC.ERROR

        # In case of an unexpected error, print an error message and return an error code
        except Exception as e:
            print(f"c> GET FILE FAIL, UNEXPECTED ERROR: {e}")
            return client.RC.ERROR

        # Finally, close the socket
        finally:
            sock.close()

    # ========== USER INTERFACE METHODS ==========
    @staticmethod
    def shell():
        """
        Command-line interface for the client to interact with the server and other users. Used to call protocol functions.
        """
        while True:
            try:
                # Prompt the user for input and split the input into command and arguments
                user_input = input("c> ").strip()
                if not user_input:
                    continue

                command_parts = user_input.split(maxsplit=2)
                command = command_parts[0].upper()

                # Handle the commands based on user input
                if command == "REGISTER" and len(command_parts) == 2:
                    client.register(command_parts[1])

                elif command == "UNREGISTER" and len(command_parts) == 2:
                    client.unregister(command_parts[1])

                elif command == "CONNECT" and len(command_parts) == 2:
                    client.connect(command_parts[1])

                elif command == "DISCONNECT" and len(command_parts) == 2:
                    client.disconnect(command_parts[1])

                elif command == "PUBLISH" and len(command_parts) == 3:
                    client.publish(command_parts[1], command_parts[2])

                elif command == "DELETE" and len(command_parts) == 2:
                    client.delete(command_parts[1])

                elif command == "LIST_USERS":
                    client.list_users()

                elif command == "LIST_CONTENT" and len(command_parts) == 2:
                    client.list_content(command_parts[1])

                elif command == "GET_FILE" and len(command_parts) == 4:
                    client.get_file(command_parts[1], command_parts[2], command_parts[3])

                elif command == "EXIT":
                    print("c> Exiting...")
                    if client._username is not None:
                        client.disconnect(client._username)

                    break

                else:
                    print("c> Invalid command or incorrect number of arguments.")

            except Exception as e:
                print(f"c> Error: {e}")

    #TODO: Currently only a string is supported for the server address as intended use is entering localhost for testing purposes. In the future, considering offering support to other IP addresses as well. This will require additional validation and parsing of the server address input.
    @staticmethod
    def print_usage():
        """
        Print the usage instructions for the client.
        """
        print("Usage: python3 client.py -s <server_address> -p <server_port>")
        print("Example: python3 client.py -s localhost -p 8080")

    @staticmethod
    def parse_args():
        """
        Parse command-line arguments for the client. Sets server address and port if parsed successfully.
        :return: True if arguments are parsed successfully, False otherwise.
        """
        parser = argparse.ArgumentParser()
        parser.add_argument('-s', '--server', type=str, required=True, help='Server address')
        parser.add_argument('-p', '--port', type=int, required=True, help='Server port')
        args = parser.parse_args()

        # Validate the server address
        if (args.s is None):
            parser.error("Server address is required.")
            return False

        # Validate the server port
        if ((args.p < 1024) or (args.p > 65535)):
            parser.error("Server port must be between 1024 and 65535.")
            return False

        # Set the server address and port in the client
        client._server = args.s
        client._port = args.p

        return True

    # ========== MAIN ==========
    @staticmethod
    def main(argv):
        """
        
        """
        if (not client.parseArguments(argv)):
            client.usage()
            return

        client.shell()
        print('+++ FINISHED +++')


if __name__=="__main__":
    client.main([])