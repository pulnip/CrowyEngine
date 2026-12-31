#pragma once

#include "Primitives.hpp"

namespace Crowy
{
    namespace Socket
    {
        using Handle = isize;

        inline constexpr Handle Invalid = -1;

        void initialize();

        Handle createTcp();
        void closeSocket(Handle);

        bool setNonBlocking(Handle);
        // SO_REUSEADDR on POSIX, to rebind through TIME_WAIT; on Windows that
        // would allow hijacking, so SO_EXCLUSIVEADDRUSE
        bool setReuseAddress(Handle);
        // a peer that hung up must not kill the process on the next send
        bool setNoSigPipe(Handle);

        bool bindLoopback(Handle, u16 port);
        bool listenOn(Handle, int backlog);
        // invalid when nothing is waiting (wouldBlock()) or on error
        Handle acceptOne(Handle);
        bool connectLoopback(Handle, u16 port);

        // 0 when the peer closed, < 0 on error (check wouldBlock())
        isize receiveSome(Handle, void* buffer, usize bytes);
        isize sendSome(Handle, const void* buffer, usize bytes);

        bool wouldBlock();
        int lastError();

        u16 boundPort(Handle);
    }
}
