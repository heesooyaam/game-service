#pragma once

#include <library/common/struct/ring_buffer/ring_buffer.h>

#include <library/event_loop/channel.h>
#include <library/io/socket.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>

namespace NEventLoop {

    inline constexpr size_t MAX_READ_BUFFER_SIZE = 8 * 1024;
    inline constexpr size_t MAX_WRITE_BUFFER_SIZE = 64 * 1024;

    inline constexpr size_t READ_CHUNK_SIZE = 4 * 1024;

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

        TConnection(
            NIO::TSocket&& socket,
            TEventLoop& event_loop,
            TDataHandlerCallback data_handler_callback,
            TCloseCallback close_callback,
            TErrorCallback error_callback = {}
        );

        TConnection(const TConnection&) = delete;
        TConnection& operator=(const TConnection&) = delete;

        TConnection(TConnection&&) = delete;
        TConnection& operator=(TConnection&&) = delete;

        void activate();
        void close();

        void send(std::span<const std::byte> data);

        int32_t fd() const noexcept;
        EConnectionState state() const noexcept;

    private:
        void handle_read();
        void handle_write();
        void handle_close();
        void handle_error();

    private:
        using TReadBuffer = std::vector<std::byte>;
        using TWriteBuffer = NCommon::NStruct::TRingBuffer<std::byte>;

        NIO::TSocket socket_;
        TChannel channel_;

        TDataHandlerCallback data_handler_callback_;
        TCloseCallback close_callback_;
        TErrorCallback error_callback_;

        TReadBuffer read_buffer_;
        TWriteBuffer write_buffer_;

        EConnectionState state_ = EConnectionState::CREATED;    
    };
    
} // namespace NEventLoop
