#ifndef _WIN32
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static long filelength(int fd)
{
	struct stat st;
	return (fstat(fd, &st) == 0) ? static_cast<long>(st.st_size) : -1L;
}
#else
#error "This file is only for non-Windows platforms"
#endif
