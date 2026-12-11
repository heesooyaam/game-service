#define NTEST_MAIN

#include <library/test_framework/test.h>

#include <library/event_loop/channel.h>
#include <library/event_loop/connection.h>
#include <library/event_loop/error_event_loop.h>
#include <library/event_loop/event_loop.h>
#include <library/io/fd.h>
#include <library/io/socket.h>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace NEventLoop::NTests {

    namespace {

        using TBytes = std::vector<std::byte>;
        using TClock = std::chrono::steady_clock;
        constexpr auto IO_TIMEOUT = std::chrono::seconds(3);

        class TCallbackError : public std::runtime_error {
        public:
            TCallbackError()
                : std::runtime_error("test callback failed")
            {}
        };

        std::span<const std::byte> as_bytes(std::string_view text) {
            return std::as_bytes(std::span(text.data(), text.size()));
        }

        TBytes make_bytes(std::string_view text) {
            auto bytes = as_bytes(text);
            return TBytes(bytes.begin(), bytes.end());
        }

        TBytes make_payload(size_t size, size_t seed = 0) {
            TBytes data(size);
            for (size_t i = 0; i < size; ++i) {
                data[i] = static_cast<std::byte>((i + seed) % 251);
            }
            return data;
        }

        size_t consume_all(TConnection&, std::span<const std::byte> data) {
            return data.size();
        }

        void ignore_close(TConnection&) {}

        void wait_for_io(int32_t fd, short events, TClock::time_point deadline) {
            pollfd descriptor{};
            descriptor.fd = fd;
            descriptor.events = events;

            while (true) {
                const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(
                    deadline - TClock::now()
                );
                if (remaining.count() <= 0) {
                    throw std::runtime_error("socket operation timed out");
                }

                const int result = ::poll(
                    &descriptor, 1, static_cast<int>(remaining.count())
                );
                if (result > 0) {
                    return;
                }
                if (result == 0) {
                    throw std::runtime_error("socket operation timed out");
                }
                if (errno != EINTR) {
                    throw std::runtime_error("poll failed");
                }
            }
        }

        struct TConnectedSockets {
            NIO::TFdWrapper client_fd;
            NIO::TSocket server_socket;
        };

        TConnectedSockets make_connected_sockets() {
            NIO::TServerSocket server;
            server.bind({"127.0.0.1", 0});
            server.listen();

            sockaddr_in address{};
            socklen_t address_size = sizeof(address);
            if (::getsockname(
                server.fd(),
                reinterpret_cast<sockaddr*>(&address),
                &address_size
            ) == -1) {
                throw std::runtime_error("getsockname failed");
            }

            const int32_t fd = ::socket(
                AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0
            );
            if (fd == -1) {
                throw std::runtime_error("socket failed");
            }
            NIO::TFdWrapper client_fd(fd);
            const auto deadline = TClock::now() + IO_TIMEOUT;

            if (::connect(
                fd,
                reinterpret_cast<const sockaddr*>(&address),
                sizeof(address)
            ) == -1) {
                if (errno != EINPROGRESS && errno != EINTR) {
                    throw std::runtime_error("connect failed");
                }
                wait_for_io(fd, POLLOUT, deadline);

                int error = 0;
                socklen_t error_size = sizeof(error);
                if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &error_size) == -1 ||
                    error != 0) {
                    throw std::runtime_error("connect failed");
                }
            }

            while (true) {
                if (auto socket = server.accept()) {
                    return {std::move(client_fd), std::move(*socket)};
                }
                wait_for_io(server.fd(), POLLIN, deadline);
            }
        }

        void send_all(int32_t fd, std::span<const std::byte> data) {
            const auto deadline = TClock::now() + IO_TIMEOUT;
            while (!data.empty()) {
                if (TClock::now() >= deadline) {
                    throw std::runtime_error("send_all timed out");
                }
                const auto result = ::send(
                    fd, data.data(), data.size(), MSG_NOSIGNAL | MSG_DONTWAIT
                );
                if (result > 0) {
                    data = data.subspan(static_cast<size_t>(result));
                } else if (result < 0 && errno == EINTR) {
                    continue;
                } else if (result < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                    wait_for_io(fd, POLLOUT, deadline);
                } else {
                    throw std::runtime_error("client send failed");
                }
            }
        }

        // Unregister auxiliary channels even when run() or a test throws.
        class TScopedChannel {
        public:
            TScopedChannel(TEventLoop& event_loop, int32_t fd)
                : channel(event_loop, fd)
            {}

            ~TScopedChannel() {
                channel.remove();
            }

            TScopedChannel(const TScopedChannel&) = delete;
            TScopedChannel& operator=(const TScopedChannel&) = delete;

            TChannel channel;
        };

        // A timerfd watchdog keeps a missing read/write/close event from hanging
        // the test. All callbacks still execute in the event-loop thread.
        void run_with_timeout(TEventLoop& event_loop) {
            const int32_t fd = ::timerfd_create(
                CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC
            );
            if (fd == -1) {
                throw std::runtime_error("timerfd_create failed");
            }
            NIO::TFdWrapper timer_fd(fd);
            bool timed_out = false;
            TScopedChannel timer(event_loop, timer_fd.get());
            timer.channel.set_read_callback([&] {
                timed_out = true;
                event_loop.stop();
            });
            timer.channel.enable_reading();

            itimerspec timeout{};
            timeout.it_value.tv_sec = IO_TIMEOUT.count();
            if (::timerfd_settime(timer_fd.get(), 0, &timeout, nullptr) == -1) {
                throw std::runtime_error("timerfd_settime failed");
            }

            event_loop.run();
            if (timed_out) {
                throw std::runtime_error("event loop timed out");
            }
        }

        struct TConnectionFixture {
            TEventLoop event_loop;
            TConnectedSockets sockets = make_connected_sockets();

            size_t close_calls = 0;
            size_t error_calls = 0;
            EConnectionState state_on_close = EConnectionState::CREATED;
            std::unique_ptr<TConnection> connection;

            ~TConnectionFixture() {
                if (connection && connection->state() == EConnectionState::ACTIVE) {
                    try {
                        connection->close();
                    } catch (...) {
                        // A throwing close callback may leave an unregistered,
                        // CLOSED object. A failed unregister is not recoverable
                        // by destroying a still-registered test connection.
                        if (connection->state() != EConnectionState::CLOSED) {
                            std::terminate();
                        }
                    }
                }
            }

            TConnection& create(
                TConnection::TDataHandlerCallback data_handler = consume_all,
                bool with_error_callback = true,
                TConnection::TCloseCallback on_close = {},
                TConnection::TErrorCallback on_error = {}
            ) {
                TConnection::TErrorCallback error_handler;
                if (with_error_callback) {
                    error_handler = [this, callback = std::move(on_error)](TConnection& conn) {
                        ++error_calls;
                        if (callback) {
                            callback(conn);
                        }
                    };
                }

                connection = std::make_unique<TConnection>(
                    std::move(sockets.server_socket),
                    event_loop,
                    std::move(data_handler),
                    [this, callback = std::move(on_close)](TConnection& conn) {
                        ++close_calls;
                        state_on_close = conn.state();
                        if (callback) {
                            callback(conn);
                        }
                        event_loop.stop();
                    },
                    std::move(error_handler)
                );
                return *connection;
            }

            void run() {
                run_with_timeout(event_loop);
            }

            void send_from_client(std::span<const std::byte> data) {
                send_all(sockets.client_fd.get(), data);
            }

            TBytes receive_from_connection(size_t expected_size) {
                TBytes received;
                received.reserve(expected_size);
                TScopedChannel reader(event_loop, sockets.client_fd.get());
                reader.channel.set_read_callback([&] {
                    std::array<std::byte, 4096> buffer;
                    const auto result = ::recv(
                        sockets.client_fd.get(), buffer.data(), buffer.size(), MSG_DONTWAIT
                    );
                    if (result > 0) {
                        auto data = std::span(buffer).first(static_cast<size_t>(result));
                        received.insert(received.end(), data.begin(), data.end());
                        if (received.size() >= expected_size) {
                            event_loop.stop();
                        }
                        return;
                    }
                    if (result < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) {
                        return;
                    }
                    throw std::runtime_error("client recv failed or unexpected EOF");
                });
                reader.channel.enable_reading();
                run();
                return received;
            }
        };

        static_assert(!std::is_copy_constructible_v<TConnection>);
        static_assert(!std::is_copy_assignable_v<TConnection>);
        static_assert(!std::is_move_constructible_v<TConnection>);
        static_assert(!std::is_move_assignable_v<TConnection>);

    } // namespace

    TEST_CASE(test_connection_initial_state) {
        TConnectionFixture fixture;
        const auto fd = fixture.sockets.server_socket.fd();
        auto& connection = fixture.create();

        CHECK_EQ(connection.fd(), fd);
        CHECK(connection.state() == EConnectionState::CREATED);
        CHECK_EQ(fixture.close_calls, size_t{0});
    }

    TEST_CASE(test_connection_invalid_data_callback) {
        TEventLoop event_loop;
        auto sockets = make_connected_sockets();
        auto create = [&] {
            TConnection connection(
                std::move(sockets.server_socket), event_loop, {}, ignore_close
            );
        };
        CHECK_THROWS_AS(create(), NError::TConnectionInvalidCallbackError);
    }

    TEST_CASE(test_connection_invalid_close_callback) {
        TEventLoop event_loop;
        auto sockets = make_connected_sockets();
        auto create = [&] {
            TConnection connection(
                std::move(sockets.server_socket), event_loop, consume_all, {}
            );
        };
        CHECK_THROWS_AS(create(), NError::TConnectionInvalidCallbackError);
    }

    TEST_CASE(test_connection_activate_and_close) {
        TConnectionFixture fixture;
        auto& connection = fixture.create();
        connection.activate();
        connection.activate();
        CHECK(connection.state() == EConnectionState::ACTIVE);

        connection.close();
        connection.close();
        CHECK(connection.state() == EConnectionState::CLOSED);
        CHECK(fixture.state_on_close == EConnectionState::CLOSED);
        CHECK_EQ(fixture.close_calls, size_t{1});
        CHECK_EQ(fixture.error_calls, size_t{0});
        CHECK_THROWS_AS(connection.activate(), NError::TConnectionBadStateError);
    }

    TEST_CASE(test_connection_close_before_activation) {
        TConnectionFixture fixture;
        auto& connection = fixture.create();
        connection.close();
        connection.close();

        CHECK(connection.state() == EConnectionState::CLOSED);
        CHECK(fixture.state_on_close == EConnectionState::CLOSED);
        CHECK_EQ(fixture.close_calls, size_t{1});
        CHECK_THROWS_AS(connection.activate(), NError::TConnectionBadStateError);
    }

    TEST_CASE(test_connection_send_in_bad_state) {
        TConnectionFixture fixture;
        auto& connection = fixture.create();
        CHECK_THROWS_AS(connection.send(as_bytes("abc")), NError::TConnectionBadStateError);
        connection.activate();
        connection.close();
        CHECK_THROWS_AS(connection.send(as_bytes("abc")), NError::TConnectionBadStateError);
    }

    TEST_CASE(test_connection_empty_send_and_optional_error_callback) {
        TConnectionFixture fixture;
        auto& connection = fixture.create(consume_all, false);
        connection.activate();
        connection.send({});
        connection.send(as_bytes("abc"));
        CHECK(fixture.receive_from_connection(3) == make_bytes("abc"));
        connection.close();
        CHECK_EQ(fixture.close_calls, size_t{1});
    }

    TEST_CASE(test_connection_write_buffer_limit) {
        TConnectionFixture fixture;
        auto& connection = fixture.create();
        connection.activate();
        const auto oversized = make_payload(MAX_WRITE_BUFFER_SIZE + 1);
        CHECK_THROWS_AS(connection.send(oversized), NError::TConnectionWriteBufferOverflowError);

        const auto data = make_payload(MAX_WRITE_BUFFER_SIZE);
        connection.send(data);
        CHECK_THROWS_AS(connection.send(as_bytes("x")), NError::TConnectionWriteBufferOverflowError);
        CHECK(fixture.receive_from_connection(data.size()) == data);

        // Draining the buffer must make its entire logical capacity usable again.
        connection.send(data);
        CHECK(fixture.receive_from_connection(data.size()) == data);
        CHECK(connection.state() == EConnectionState::ACTIVE);
        CHECK_EQ(fixture.error_calls, size_t{0});
    }

    TEST_CASE(test_connection_read_data) {
        TBytes received;
        const auto expected = make_bytes("hello from client");
        TConnectionFixture fixture;
        auto& connection = fixture.create([&](TConnection&, std::span<const std::byte> data) {
            received.insert(received.end(), data.begin(), data.end());
            if (received.size() >= expected.size()) {
                fixture.event_loop.stop();
            }
            return data.size();
        });
        connection.activate();
        fixture.send_from_client(expected);
        fixture.run();

        CHECK(received == expected);
        CHECK(connection.state() == EConnectionState::ACTIVE);
        CHECK_EQ(fixture.error_calls, size_t{0});
    }

    TEST_CASE(test_connection_read_unprocessed_suffix) {
        TBytes seen;
        size_t stage = 0;
        TConnectionFixture fixture;
        auto& connection = fixture.create([&](TConnection&, std::span<const std::byte> data) -> size_t {
            seen.assign(data.begin(), data.end());
            // Deliberately keep bytes between separate calls to run().
            if (stage == 0 && data.size() >= 2) {
                fixture.event_loop.stop();
                return 0;
            }
            if (stage == 1 && data.size() >= 5) {
                fixture.event_loop.stop();
                return 3;
            }
            if (stage == 2 && data.size() >= 3) {
                fixture.event_loop.stop();
                return data.size();
            }
            return 0;
        });
        connection.activate();

        fixture.send_from_client(as_bytes("HE"));
        fixture.run();
        CHECK(seen == make_bytes("HE"));

        stage = 1;
        fixture.send_from_client(as_bytes("LLO"));
        fixture.run();
        CHECK(seen == make_bytes("HELLO"));

        stage = 2;
        fixture.send_from_client(as_bytes("!"));
        fixture.run();
        CHECK(seen == make_bytes("LO!"));
        CHECK_EQ(fixture.error_calls, size_t{0});
    }

    TEST_CASE(test_connection_read_chunk_limit) {
        const auto expected = make_payload(READ_CHUNK_SIZE * 2 + 17);
        TBytes received;
        size_t largest_chunk = 0;
        size_t calls = 0;
        TConnectionFixture fixture;
        auto& connection = fixture.create([&](TConnection&, std::span<const std::byte> data) {
            ++calls;
            largest_chunk = std::max(largest_chunk, data.size());
            received.insert(received.end(), data.begin(), data.end());
            if (received.size() >= expected.size()) {
                fixture.event_loop.stop();
            }
            return data.size();
        });
        connection.activate();
        fixture.send_from_client(expected);
        fixture.run();

        CHECK(received == expected);
        CHECK(largest_chunk <= READ_CHUNK_SIZE);
        CHECK(calls >= 3);
    }

    TEST_CASE(test_connection_echo) {
        TConnectionFixture fixture;
        auto& connection = fixture.create([](TConnection& conn, std::span<const std::byte> data) {
            conn.send(data);
            return data.size();
        });
        connection.activate();
        const auto expected = make_payload(4097);
        fixture.send_from_client(expected);
        CHECK(fixture.receive_from_connection(expected.size()) == expected);
        CHECK_EQ(fixture.error_calls, size_t{0});
    }

    TEST_CASE(test_connection_write_wraparound) {
        TConnectionFixture fixture;
        auto& connection = fixture.create();
        connection.activate();

        // With the current geometric growth policy, 13 bytes give capacity 16.
        // After draining, the next 8 bytes cross the physical buffer boundary.
        const auto first = make_payload(13);
        connection.send(first);
        CHECK(fixture.receive_from_connection(first.size()) == first);

        const auto second = make_payload(8, 41);
        connection.send(second);
        CHECK(fixture.receive_from_connection(second.size()) == second);
        CHECK_EQ(fixture.error_calls, size_t{0});
    }

    TEST_CASE(test_connection_write_order_with_small_socket_send_buffer) {
        TConnectionFixture fixture;
        auto& connection = fixture.create();
        const int buffer_size = 4096;
        CHECK_EQ(::setsockopt(connection.fd(), SOL_SOCKET, SO_SNDBUF,
                             &buffer_size, sizeof(buffer_size)), 0);
        connection.activate();

        const auto first = make_payload(MAX_WRITE_BUFFER_SIZE / 2, 1);
        const auto second = make_payload(MAX_WRITE_BUFFER_SIZE - first.size(), 97);
        TBytes expected = first;
        expected.insert(expected.end(), second.begin(), second.end());
        connection.send(first);
        connection.send(second);

        CHECK(fixture.receive_from_connection(expected.size()) == expected);
        CHECK_EQ(fixture.error_calls, size_t{0});
    }

    TEST_CASE(test_connection_read_buffer_limit) {
        size_t largest_buffer = 0;
        TConnectionFixture fixture;
        auto& connection = fixture.create([&](TConnection&, std::span<const std::byte> data) -> size_t {
            largest_buffer = std::max(largest_buffer, data.size());
            return 0;
        });
        connection.activate();
        // The extra byte guarantees that a further EPOLLIN is available even
        // if the implementation checks the full buffer only on the next event.
        fixture.send_from_client(make_payload(MAX_READ_BUFFER_SIZE + 1));
        fixture.run();

        CHECK_EQ(largest_buffer, MAX_READ_BUFFER_SIZE);
        CHECK(connection.state() == EConnectionState::CLOSED);
        CHECK_EQ(fixture.error_calls, size_t{1});
        CHECK_EQ(fixture.close_calls, size_t{1});
    }

    TEST_CASE(test_connection_peer_eof) {
        size_t data_calls = 0;
        TConnectionFixture fixture;
        auto& connection = fixture.create([&](TConnection&, std::span<const std::byte> data) {
            ++data_calls;
            return data.size();
        });
        connection.activate();
        CHECK_EQ(::shutdown(fixture.sockets.client_fd.get(), SHUT_WR), 0);
        fixture.run();

        CHECK(connection.state() == EConnectionState::CLOSED);
        CHECK_EQ(data_calls, size_t{0});
        CHECK_EQ(fixture.close_calls, size_t{1});
        CHECK_EQ(fixture.error_calls, size_t{0});
    }

    TEST_CASE(test_connection_read_before_peer_eof) {
        TBytes received;
        const auto expected = make_bytes("last message");
        TConnectionFixture fixture;
        auto& connection = fixture.create([&](TConnection&, std::span<const std::byte> data) {
            received.insert(received.end(), data.begin(), data.end());
            return data.size();
        });
        connection.activate();
        fixture.send_from_client(expected);
        CHECK_EQ(::shutdown(fixture.sockets.client_fd.get(), SHUT_WR), 0);
        fixture.run();

        CHECK(received == expected);
        CHECK(connection.state() == EConnectionState::CLOSED);
        CHECK_EQ(fixture.close_calls, size_t{1});
        CHECK_EQ(fixture.error_calls, size_t{0});
    }

    TEST_CASE(test_connection_data_callback_can_close) {
        size_t data_calls = 0;
        TConnectionFixture fixture;
        auto& connection = fixture.create([&](TConnection& conn, std::span<const std::byte> data) {
            ++data_calls;
            conn.close();
            return data.size();
        });
        connection.activate();
        fixture.send_from_client(as_bytes("close me"));
        fixture.run();

        CHECK_EQ(data_calls, size_t{1});
        CHECK(connection.state() == EConnectionState::CLOSED);
        CHECK_EQ(fixture.close_calls, size_t{1});
        CHECK_EQ(fixture.error_calls, size_t{0});
    }

    TEST_CASE(test_connection_peer_reset_calls_error_and_close) {
        TConnectionFixture fixture;
        auto& connection = fixture.create();
        connection.activate();
        linger option{};
        option.l_onoff = 1;
        option.l_linger = 0;
        CHECK_EQ(::setsockopt(fixture.sockets.client_fd.get(), SOL_SOCKET, SO_LINGER,
                             &option, sizeof(option)), 0);
        fixture.sockets.client_fd.close();
        fixture.run();

        CHECK(connection.state() == EConnectionState::CLOSED);
        CHECK_EQ(fixture.error_calls, size_t{1});
        CHECK_EQ(fixture.close_calls, size_t{1});
    }

    TEST_CASE(test_connection_data_callback_exception_propagates) {
        TConnectionFixture fixture;
        auto& connection = fixture.create([](TConnection&, std::span<const std::byte>) -> size_t {
            throw TCallbackError();
        });
        connection.activate();
        fixture.send_from_client(as_bytes("abc"));
        CHECK_THROWS_AS(fixture.run(), TCallbackError);

        CHECK(connection.state() == EConnectionState::ACTIVE);
        CHECK_EQ(fixture.close_calls, size_t{0});
        CHECK_EQ(fixture.error_calls, size_t{0});
    }

    TEST_CASE(test_connection_close_callback_exception_propagates) {
        TConnectionFixture fixture;
        auto& connection = fixture.create(
            consume_all, true, [](TConnection&) { throw TCallbackError(); }
        );
        connection.activate();
        CHECK_EQ(::shutdown(fixture.sockets.client_fd.get(), SHUT_WR), 0);
        CHECK_THROWS_AS(fixture.run(), TCallbackError);

        CHECK(connection.state() == EConnectionState::CLOSED);
        CHECK_EQ(fixture.close_calls, size_t{1});
        connection.close();
        CHECK_EQ(fixture.close_calls, size_t{1});
    }

    TEST_CASE(test_connection_error_callback_exception_propagates) {
        TConnectionFixture fixture;
        auto& connection = fixture.create(
            [](TConnection&, std::span<const std::byte>) -> size_t { return 0; },
            true,
            {},
            [](TConnection&) { throw TCallbackError(); }
        );
        connection.activate();
        fixture.send_from_client(make_payload(MAX_READ_BUFFER_SIZE + 1));
        CHECK_THROWS_AS(fixture.run(), TCallbackError);

        CHECK(connection.state() == EConnectionState::ACTIVE);
        CHECK_EQ(fixture.error_calls, size_t{1});
        CHECK_EQ(fixture.close_calls, size_t{0});
    }

    TEST_CASE(test_connection_deferred_destruction) {
        bool callback_returned_from_close = false;
        bool fd_alive_after_close = false;
        bool destruction_after_callback = false;
        TConnectionFixture fixture;
        auto& connection = fixture.create(
            [&](TConnection& conn, std::span<const std::byte> data) {
                conn.close();
                fd_alive_after_close = ::fcntl(conn.fd(), F_GETFD) != -1;
                callback_returned_from_close = true;
                return data.size();
            },
            true,
            [&](TConnection&) {
                fixture.event_loop.add_task([&] {
                    destruction_after_callback = callback_returned_from_close;
                    fixture.connection.reset();
                });
            }
        );
        const auto fd = connection.fd();
        connection.activate();
        fixture.send_from_client(as_bytes("close"));
        fixture.run();

        CHECK(callback_returned_from_close);
        CHECK(fd_alive_after_close);
        CHECK(destruction_after_callback);
        CHECK(!fixture.connection);
        const auto fd_result = ::fcntl(fd, F_GETFD);
        const auto fd_errno = errno;
        CHECK_EQ(fd_result, -1);
        CHECK_EQ(fd_errno, EBADF);
        CHECK_EQ(fixture.close_calls, size_t{1});
    }

} // namespace NEventLoop::NTests
