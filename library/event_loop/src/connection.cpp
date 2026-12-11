#include <library/event_loop/connection.h>
#include <library/event_loop/error_event_loop.h>

#include <library/io/error_io.h>

#include <algorithm>
#include <cassert>
#include <iterator>
#include <utility>

namespace NEventLoop {

    TConnection::TConnection(
        NIO::TSocket&& socket,
        TEventLoop& event_loop,
        TDataHandlerCallback data_handler_callback,
        TCloseCallback close_callback,
        TErrorCallback error_callback
    )
        : socket_(std::move(socket))
        , channel_(event_loop, socket_.fd())
        , data_handler_callback_(std::move(data_handler_callback))
        , close_callback_(std::move(close_callback))
        , error_callback_(std::move(error_callback))
    {
        if (!data_handler_callback_ || !close_callback_) {
            throw NError::TConnectionInvalidCallbackError();
        }

        channel_.set_close_callback(
            [this]() {
                handle_close();
            }
        );

        channel_.set_error_callback(
            [this]() {
                handle_error();
            }
        );

        channel_.set_read_callback(
            [this]() {
                handle_read();
            }
        );

        channel_.set_write_callback(
            [this]() {
                handle_write();
            }
        );
    }

    void TConnection::activate() {
        if (state_ == EConnectionState::ACTIVE) {
            return;
        }

        if (state_ == EConnectionState::CLOSED) {
            throw NError::TConnectionBadStateError("activate");
        }

        channel_.enable_reading();
        state_ = EConnectionState::ACTIVE;
    }

    void TConnection::close() {
        if (state_ == EConnectionState::CLOSED) {
            return;
        }

        channel_.remove();
        state_ = EConnectionState::CLOSED;
        close_callback_(*this);
    }

    void TConnection::send(std::span<const std::byte> data) {
        if (state_ != EConnectionState::ACTIVE) {
            throw NError::TConnectionBadStateError("send");
        }

        if (data.empty()) {
            return;
        }

        if (data.size() > MAX_WRITE_BUFFER_SIZE - write_buffer_.size()) {
            throw NError::TConnectionWriteBufferOverflowError(
                write_buffer_.size(),
                data.size(),
                MAX_WRITE_BUFFER_SIZE
            );
        }

        const size_t old_size = write_buffer_.size();

        try {
            std::copy(
                data.begin(),
                data.end(),
                std::back_inserter(write_buffer_)
            );

            channel_.enable_writing();
        } catch (...) {
            write_buffer_.resize(old_size);
            throw;
        }
    }

    int32_t TConnection::fd() const noexcept {
        return socket_.fd();
    }

    EConnectionState TConnection::state() const noexcept {
        return state_;
    }

    void TConnection::handle_read() {
        if (read_buffer_.size() == MAX_READ_BUFFER_SIZE) {
            handle_error();
            return;
        }

        const size_t old_size = read_buffer_.size();

        const size_t read_size = std::min(
            READ_CHUNK_SIZE,
            MAX_READ_BUFFER_SIZE - old_size
        );

        read_buffer_.resize(old_size + read_size);
        NIO::TIOResult result;

        try {
            result = socket_.recv(
                std::span(read_buffer_).subspan(old_size)
            );
        } catch (const NIO::NError::TSocketRecvError&) {
            read_buffer_.resize(old_size);
            handle_error();
            return;
        } catch (...) {
            read_buffer_.resize(old_size);
            throw;
        }

        read_buffer_.resize(old_size + result.process_bytes);

        if (result.status == NIO::EIOStatus::CLOSED) {
            handle_close();
            return;
        }

        if (result.status == NIO::EIOStatus::SUCCESS) {
             const size_t processed_bytes = data_handler_callback_(
                *this,
                std::span<const std::byte>(read_buffer_)
            );

            if (state_ == EConnectionState::CLOSED) {
                return;
            }

            assert(processed_bytes <= read_buffer_.size());

            read_buffer_.erase(
                read_buffer_.begin(),
                read_buffer_.begin() + static_cast<ptrdiff_t>(processed_bytes)
            );
        }
    }

    void TConnection::handle_write() {
        for (const auto& segment : write_buffer_.segments()) {
            if (segment.empty()) {
                break;
            }

            const size_t segment_size = segment.size();
            NIO::TIOResult result;

            try {
                result = socket_.send(segment);
            } catch (const NIO::NError::TSocketSendError&) {
                handle_error();
                return;
            }

            switch (result.status) {
                case NIO::EIOStatus::SUCCESS: {
                    for (size_t i = 0; i < result.process_bytes; ++i) {
                        write_buffer_.pop_front();
                    }
                    break;
                }

                case NIO::EIOStatus::NOT_READY: {
                    return;
                }

                case NIO::EIOStatus::INTERRUPTED: {
                    return;
                }

                case NIO::EIOStatus::CLOSED: {
                    assert(false);
                    break;
                }
            }

            if (segment_size != result.process_bytes) {
                break;
            }
        }

        if (write_buffer_.empty()) {
            try {
                channel_.disable_writing();
            } catch (const NError::TEpollModifyError&) {
                handle_error();
            }
        }
    }

    void TConnection::handle_close() {
        close();        
    }

    void TConnection::handle_error() {
        if (error_callback_) {
            error_callback_(*this);
        }

        close();
    }

} // namespace NEventLoop
