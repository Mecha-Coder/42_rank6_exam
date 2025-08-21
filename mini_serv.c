#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <signal.h>

int idCount = 0, serverFd, maxFd;
int ids[65536];
char *msgs[65536];

fd_set readSet, writeSet, activeSet;
char notify[42];

/////////////////////////////////////////////////////////

int extract_message(char **buf, char **msg)
{
	char *newbuf;
	int i;

	*msg = 0;
	if (*buf == 0)
		return (0);
	i = 0;
	while ((*buf)[i])
	{
		if ((*buf)[i] == '\n')
		{
			newbuf = calloc(1, sizeof(*newbuf) * (strlen(*buf + i + 1) + 1));
			if (newbuf == 0)
				return (-1);
			strcpy(newbuf, *buf + i + 1);
			*msg = *buf;
			(*msg)[i + 1] = 0;
			*buf = newbuf;
			return (1);
		}
		i++;
	}
	return (0);
}

char *str_join(char *buf, char *add)
{
	char *newbuf;
	int len;

	if (buf == 0)
		len = 0;
	else
		len = strlen(buf);
	newbuf = malloc(sizeof(*newbuf) * (len + strlen(add) + 1));
	if (newbuf == 0)
		return (0);
	newbuf[0] = 0;
	if (buf != 0)
		strcat(newbuf, buf);
	free(buf);
	strcat(newbuf, add);
	return (newbuf);
}

/////////////////////////////////////////////////////////

void exitError(char *err)
{
	char fatal[] = "Fatal error\n";

	if (!err)
		write(2, fatal, strlen(fatal));
	else
		write(2, err, strlen(err));
	exit(1);
}

void exitOk(int sig)
{
	(void)sig;
	exit(0);
}

void broadcast(int author, char *msg)
{
	for (int fd = 0; fd <= maxFd; fd++)
	{
		if (FD_ISSET(fd, &writeSet) && fd != author)
			send(fd, msg, strlen(msg), 0);
	}
}

void handleAccept()
{
	int newFd = accept(serverFd, NULL, NULL);
	if (newFd == -1)
		exitError(NULL);

	maxFd = newFd > maxFd ? newFd : maxFd;
	msgs[newFd] = NULL;
	ids[newFd] = idCount++;
	FD_SET(newFd, &activeSet);

	sprintf(notify, "server: client %d just arrived\n", ids[newFd]);
	broadcast(newFd, notify);
}

void sendMessage(int fd)
{
	char *msg;

	while (extract_message(&msgs[fd], &msg))
	{
		sprintf(notify, "client %d: ", ids[fd]);
		broadcast(fd, notify);
		broadcast(fd, msg);
		free(msg);
	}
}

void handleMessage(int fd)
{
	char buffer[1001];
	int bytes = recv(fd, buffer, sizeof(buffer) - 1, 0);
	if (bytes <= 0)
	{
		sprintf(notify, "server: client %d just left\n", ids[fd]);
		broadcast(fd, notify);
		FD_CLR(fd, &activeSet);
		free(msgs[fd]);
		close(fd);
		return;
	}

	buffer[bytes] = '\0';
	msgs[fd] = str_join(msgs[fd], buffer);
	sendMessage(fd);
}

void initServer(int port)
{
	struct sockaddr_in servaddr;

	memset(&servaddr, 0, sizeof(servaddr));
	servaddr.sin_family = AF_INET;
	servaddr.sin_addr.s_addr = htonl(2130706433);
	servaddr.sin_port = htons(port);

	serverFd = socket(AF_INET, SOCK_STREAM, 0);
	if (serverFd == -1 ||
		bind(serverFd, (const struct sockaddr *)&servaddr, sizeof(servaddr)) == -1 ||
		listen(serverFd, SOMAXCONN) == -1)
		exitError(NULL);

	maxFd = serverFd;
	FD_ZERO(&activeSet);
	FD_SET(maxFd, &activeSet);
}

int main(int ac, char **av)
{
	if (ac != 2)
		exitError("Wrong number of arguments\n");
	signal(SIGINT, exitOk);
	initServer(atoi(av[1]));

	while (1)
	{
		readSet = writeSet = activeSet;
		if (select(maxFd + 1, &readSet, &writeSet, NULL, NULL) == -1)
			exitError(NULL);

		for (int fd = 0; fd <= maxFd; fd++)
		{
			if (!FD_ISSET(fd, &readSet))
				continue;
			if (fd == serverFd)
				handleAccept();
			else
				handleMessage(fd);
		}
	}
}

/* Test
Youdsa
dsabjkdnsaklmdsa
dsadad

Test testet tset

*/