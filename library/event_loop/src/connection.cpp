#include <library/event_loop/connection.h>
#include <library/event_loop/error_event_loop.h>

#include <utility>

namespace NEventLoop {

    TConnection::TConnection(NIO::TSocket&& socket, TEventLoop& event_loop) 
        : socket_(std::move(socket))
        , channel_(event_loop, socket_.fd())
    {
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
            throw 1;
        }

        if (!data_handler_callback_ || !close_callback_) {
            throw 1;
        }

        channel_.enable_reading();
        state_ = EConnectionState::ACTIVE;
    }

    void TConnection::close() {
        if (state_ == EConnectionState::CLOSED) {
            return;
        }

        if (state_ == EConnectionState::CREATED) {
            throw 1;
        }

        channel_.remove();
        state_ = EConnectionState::CLOSED;
        close_callback_(*this);
    }

    void TConnection::set_data_handler_callback(TDataHandlerCallback callback) {
        if (state_ != EConnectionState::CREATED) {
            throw 1;
        }

        data_handler_callback_ = std::move(callback);
    }

    void TConnection::set_close_callback(TCloseCallback callback) {
        if (state_ != EConnectionState::CREATED) {
            throw 1;
        }

        close_callback_ = std::move(callback);
    }


    void TConnection::set_error_callback(TErrorCallback callback) {
        if (state_ != EConnectionState::CREATED) {
            throw 1;
        }

        error_callback_ = std::move(callback);
    }

    void TConnection::send(std::span<const std::byte> data) {
        if (state_ != EConnectionState::ACTIVE) {
            throw 1;
        }

        if (data.empty()) {
            return;
        }

        if (data.size() > MAX_WRITE_BUFFER_SIZE - write_buffer_.size()) {
            throw 1;
        }
        
        write_buffer_.insert(
            write_buffer_.end(), 
            data.begin(), 
            data.end()
        );

        try {
            channel_.enable_writing();
        } catch (const NError::TEpollModifyError&) {
            write_buffer_.resize(write_buffer_.size() - data.size());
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

    }

    void TConnection::handle_write() {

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
