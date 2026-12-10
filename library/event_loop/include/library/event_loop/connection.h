#pragma once

#include <library/event_loop/channel.h>
#include <library/io/socket.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>

namespace NEventLoop {

    inline constexpr size_t MAX_WRITE_BUFFER_SIZE = 64 * 1024;

    class TEventLoop;
    
    enum class EConnectionState : uint8_t {
        CREATED = 0,
        ACTIVE,
        CLOSED
    };

    class TConnection {
    public:    
        using TDataHandlerCallback = std::function<
            size_t(TConnection&, std::span<const std::byte>)
        >;

        using TCloseCallback = std::function<void(TConnection&)>;
        using TErrorCallback = std::function<void(TConnection&)>;

        TConnection(NIO::TSocket&& socket, TEventLoop& event_loop);

        TConnection(const TConnection&) = delete;
        TConnection& operator=(const TConnection&) = delete;

        TConnection(TConnection&&) = delete;
        TConnection& operator=(TConnection&&) = delete;

        void activate();
        void close();

        void set_data_handler_callback(TDataHandlerCallback callback);
        void set_close_callback(TCloseCallback callback);
        void set_error_callback(TErrorCallback callback);

        void send(std::span<const std::byte> data);

        int32_t fd() const noexcept;
        EConnectionState state() const noexcept;

    private:
        void handle_read();
        void handle_write();
        void handle_close();
        void handle_error();

    private:
        using TBuffer = std::vector<std::byte>;

        NIO::TSocket socket_;
        TChannel channel_;

        TDataHandlerCallback data_handler_callback_;
        TCloseCallback close_callback_;
        TErrorCallback error_callback_;

        TBuffer read_buffer_;
        TBuffer write_buffer_;

        EConnectionState state_ = EConnectionState::CREATED;    
    };
    
} // namespace NEventLoop
