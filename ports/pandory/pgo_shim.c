/* libgcov of the Ubuntu cross compiler is built against glibc 2.39 and asks for a symbol the device's glibc 2.26 does not
   have; on 32-bit ARM it is plain fcntl. Only linked into the instrumented test tool (NBA_PGO=GEN). */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdarg.h>
int __fcntl_time64(int fd, int cmd, ...)
{
	va_list ap;
	va_start(ap, cmd);
	void *arg = va_arg(ap, void *);
	va_end(ap);
	return fcntl(fd, cmd, arg);
}
