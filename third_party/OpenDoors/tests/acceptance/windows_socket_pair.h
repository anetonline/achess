#ifndef OPENDOORS_ACCEPTANCE_WINDOWS_SOCKET_PAIR_H
#define OPENDOORS_ACCEPTANCE_WINDOWS_SOCKET_PAIR_H

#include <winsock2.h>
#include <string.h>

static BOOL ODTestCreateSocketPair(SOCKET *pDoorSocket, SOCKET *pPeerSocket)
{
   WSADATA socket_data;
   SOCKET listener = INVALID_SOCKET;
   SOCKET door_socket = INVALID_SOCKET;
   SOCKET peer_socket = INVALID_SOCKET;
   struct sockaddr_in address;
   int address_size = sizeof(address);

   if(WSAStartup(MAKEWORD(2, 2), &socket_data) != 0)
      return(FALSE);

   listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
   if(listener == INVALID_SOCKET)
      goto failure;

   memset(&address, 0, sizeof(address));
   address.sin_family = AF_INET;
   address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
   if(bind(listener, (struct sockaddr *)&address, sizeof(address)) != 0
      || listen(listener, 1) != 0
      || getsockname(listener, (struct sockaddr *)&address,
         &address_size) != 0)
   {
      goto failure;
   }

   peer_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
   if(peer_socket == INVALID_SOCKET
      || connect(peer_socket, (struct sockaddr *)&address,
         sizeof(address)) != 0)
   {
      goto failure;
   }

   door_socket = accept(listener, NULL, NULL);
   if(door_socket == INVALID_SOCKET)
      goto failure;

   closesocket(listener);
   *pDoorSocket = door_socket;
   *pPeerSocket = peer_socket;
   return(TRUE);

failure:
   if(listener != INVALID_SOCKET)
      closesocket(listener);
   if(door_socket != INVALID_SOCKET)
      closesocket(door_socket);
   if(peer_socket != INVALID_SOCKET)
      closesocket(peer_socket);
   WSACleanup();
   return(FALSE);
}

#endif
