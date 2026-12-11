#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace NEventLoop::NError {

    class TEventLoopError : public std::runtime_error {
    protected:
        explicit TEventLoopError(std::string_view label, std::string_view msg);
    };

    class TEpollCreateError : public TEventLoopError {
    public:
        TEpollCreateError();
    };

    class TEpollAddError : public TEventLoopError {
    public:
        TEpollAddError();
    };

    class TEpollModifyError : public TEventLoopError {
    public:
        TEpollModifyError();
    };

    class TEpollRemoveError : public TEventLoopError {
    public:
        TEpollRemoveError();
    };

    class TEpollWaitEventError : public TEventLoopError {
    public:
        TEpollWaitEventError(const int32_t error_code);
    };

    class TConnectionError : public TEventLoopError {
    protected:
        explicit TConnectionError(std::string_view msg);
    };

    class TConnectionInvalidCallbackError : public TConnectionError {
    public:
        TConnectionInvalidCallbackError();
    };

    class TConnectionBadStateError : public TConnectionError {
    public:
        explicit TConnectionBadStateError(std::string_view operation);
    };

    class TConnectionWriteBufferOverflowError : public TConnectionError {
    public:
        TConnectionWriteBufferOverflowError(
            size_t buffer_size,
            size_t data_size,
            size_t max_buffer_size
        );
    };

} // namespace NEventLoop::NError
