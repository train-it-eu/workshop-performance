// Chapter 5, IO: system calls, buffering, formatting, and three ways of reading a file.
//
// The files are created in the current directory: run it from a directory on a real disk
// (a build tree in /tmp is often a RAM disk, where fsync() costs nothing).

#include <benchmark/benchmark.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <format>
#include <fstream>
#include <iterator>
#include <mutex>
#include <print>
#include <string>
#include <string_view>
#include <vector>

namespace {

// --- what a system call costs -----------------------------------------------------------

[[gnu::noinline]] int plain_function(int x)
{
  benchmark::DoNotOptimize(x);
  return x + 1;
}

void call_function(benchmark::State& state)
{
  int x = 0;
  for (auto _ : state) x = plain_function(x);
  benchmark::DoNotOptimize(x);
}
BENCHMARK(call_function);

void lock_unlock_mutex(benchmark::State& state)   // nobody else wants it: no system call
{
  std::mutex m;
  for (auto _ : state) {
    m.lock();
    benchmark::DoNotOptimize(m);
    m.unlock();
  }
}
BENCHMARK(lock_unlock_mutex);

void call_getppid(benchmark::State& state)   // the cheapest system call there is
{
  for (auto _ : state) benchmark::DoNotOptimize(syscall(SYS_getppid));
}
BENCHMARK(call_getppid);

void call_clock_gettime_vdso(benchmark::State& state)   // answered in user space, no kernel entry
{
  timespec ts;
  for (auto _ : state) {
    clock_gettime(CLOCK_MONOTONIC, &ts);
    benchmark::DoNotOptimize(ts);
  }
}
BENCHMARK(call_clock_gettime_vdso);

void call_clock_gettime_syscall(benchmark::State& state)
{
  timespec ts;
  for (auto _ : state) {
    syscall(SYS_clock_gettime, CLOCK_MONOTONIC, &ts);
    benchmark::DoNotOptimize(ts);
  }
}
BENCHMARK(call_clock_gettime_syscall);

void call_write_1_byte(benchmark::State& state)
{
  const int fd = open("/dev/null", O_WRONLY);
  for (auto _ : state) benchmark::DoNotOptimize(write(fd, "x", 1));
  close(fd);
}
BENCHMARK(call_write_1_byte);

void call_write_1_byte_file(benchmark::State& state)
{
  const int fd = open("syscall.tmp", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  for (auto _ : state) benchmark::DoNotOptimize(write(fd, "x", 1));
  close(fd);
  unlink("syscall.tmp");
}
BENCHMARK(call_write_1_byte_file);

// --- writing 100 000 lines: who decides when the kernel is called -------------------------

constexpr int lines = 100'000;
constexpr std::string_view line = "2026-12-08T10:15:30.123456 sensor=1234 value=21.375 status=OK\n";

void per_line(benchmark::State& state)
{
  state.SetItemsProcessed(state.iterations() * lines);
  state.counters["ns/line"] = benchmark::Counter(lines, benchmark::Counter::kIsIterationInvariantRate |
                                                          benchmark::Counter::kInvert);
}

void write_per_line(benchmark::State& state)
{
  for (auto _ : state) {
    const int fd = open("out.tmp", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    for (int i = 0; i < lines; ++i) benchmark::DoNotOptimize(write(fd, line.data(), line.size()));
    close(fd);
  }
  per_line(state);
}
BENCHMARK(write_per_line)->Unit(benchmark::kMillisecond);

void fwrite_per_line(benchmark::State& state)
{
  for (auto _ : state) {
    std::FILE* f = std::fopen("out.tmp", "w");
    for (int i = 0; i < lines; ++i) std::fwrite(line.data(), 1, line.size(), f);
    std::fclose(f);
  }
  per_line(state);
}
BENCHMARK(fwrite_per_line)->Unit(benchmark::kMillisecond);

void fwrite_unbuffered(benchmark::State& state)
{
  for (auto _ : state) {
    std::FILE* f = std::fopen("out.tmp", "w");
    std::setvbuf(f, nullptr, _IONBF, 0);
    for (int i = 0; i < lines; ++i) std::fwrite(line.data(), 1, line.size(), f);
    std::fclose(f);
  }
  per_line(state);
}
BENCHMARK(fwrite_unbuffered)->Unit(benchmark::kMillisecond);

void fwrite_big_buffer(benchmark::State& state)
{
  std::vector<char> buffer(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    std::FILE* f = std::fopen("out.tmp", "w");
    std::setvbuf(f, buffer.data(), _IOFBF, buffer.size());
    for (int i = 0; i < lines; ++i) std::fwrite(line.data(), 1, line.size(), f);
    std::fclose(f);
  }
  per_line(state);
}
BENCHMARK(fwrite_big_buffer)->Arg(1 << 10)->Arg(1 << 12)->Arg(1 << 16)->Arg(1 << 20)->Unit(benchmark::kMillisecond);

void ofstream_newline(benchmark::State& state)
{
  for (auto _ : state) {
    std::ofstream out("out.tmp");
    for (int i = 0; i < lines; ++i) out << line.substr(0, line.size() - 1) << '\n';
  }
  per_line(state);
}
BENCHMARK(ofstream_newline)->Unit(benchmark::kMillisecond);

void ofstream_endl(benchmark::State& state)
{
  for (auto _ : state) {
    std::ofstream out("out.tmp");
    for (int i = 0; i < lines; ++i) out << line.substr(0, line.size() - 1) << std::endl;
  }
  per_line(state);
}
BENCHMARK(ofstream_endl)->Unit(benchmark::kMillisecond);

// --- formatting and writing: the same record, five interfaces -----------------------------

struct record {
  long timestamp;
  int sensor;
  double value;
};
constexpr record rec{1765188930123456, 1234, 21.375};

void format_ofstream(benchmark::State& state)
{
  for (auto _ : state) {
    std::ofstream out("out.tmp");
    for (int i = 0; i < lines; ++i)
      out << rec.timestamp << " sensor=" << rec.sensor << " value=" << rec.value << '\n';
  }
  per_line(state);
}
BENCHMARK(format_ofstream)->Unit(benchmark::kMillisecond);

void format_fprintf(benchmark::State& state)
{
  for (auto _ : state) {
    std::FILE* f = std::fopen("out.tmp", "w");
    for (int i = 0; i < lines; ++i)
      std::fprintf(f, "%ld sensor=%d value=%g\n", rec.timestamp, rec.sensor, rec.value);
    std::fclose(f);
  }
  per_line(state);
}
BENCHMARK(format_fprintf)->Unit(benchmark::kMillisecond);

void format_print_file(benchmark::State& state)
{
  for (auto _ : state) {
    std::FILE* f = std::fopen("out.tmp", "w");
    for (int i = 0; i < lines; ++i)
      std::print(f, "{} sensor={} value={}\n", rec.timestamp, rec.sensor, rec.value);
    std::fclose(f);
  }
  per_line(state);
}
BENCHMARK(format_print_file)->Unit(benchmark::kMillisecond);

void format_print_ostream(benchmark::State& state)
{
  for (auto _ : state) {
    std::ofstream out("out.tmp");
    for (int i = 0; i < lines; ++i)
      std::print(out, "{} sensor={} value={}\n", rec.timestamp, rec.sensor, rec.value);
  }
  per_line(state);
}
BENCHMARK(format_print_ostream)->Unit(benchmark::kMillisecond);

// format into our own buffer, hand the buffer to the kernel when it is full
void format_to_buffer(benchmark::State& state)
{
  std::string buffer;
  buffer.reserve(1 << 16);
  for (auto _ : state) {
    const int fd = open("out.tmp", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    for (int i = 0; i < lines; ++i) {
      std::format_to(std::back_inserter(buffer), "{} sensor={} value={}\n", rec.timestamp, rec.sensor,
                     rec.value);
      if (buffer.size() > (1 << 16) - 128) {
        benchmark::DoNotOptimize(write(fd, buffer.data(), buffer.size()));
        buffer.clear();
      }
    }
    benchmark::DoNotOptimize(write(fd, buffer.data(), buffer.size()));
    buffer.clear();
    close(fd);
  }
  per_line(state);
}
BENCHMARK(format_to_buffer)->Unit(benchmark::kMillisecond);

// std::to_chars into a line on the stack, fwrite() with the default buffer
void format_to_chars(benchmark::State& state)
{
  using namespace std::string_view_literals;
  const auto put = [](char* to, std::string_view text) { return std::ranges::copy(text, to).out; };
  for (auto _ : state) {
    std::FILE* f = std::fopen("out.tmp", "w");
    for (int i = 0; i < lines; ++i) {
      char text[128];
      char* const end = text + sizeof(text);
      char* p = std::to_chars(text, end, rec.timestamp).ptr;
      p = put(p, " sensor="sv);
      p = std::to_chars(p, end, rec.sensor).ptr;
      p = put(p, " value="sv);
      p = std::to_chars(p, end, rec.value).ptr;
      *p++ = '\n';
      std::fwrite(text, 1, static_cast<std::size_t>(p - text), f);
    }
    std::fclose(f);
  }
  per_line(state);
}
BENCHMARK(format_to_chars)->Unit(benchmark::kMillisecond);

// --- durability: fsync() ----------------------------------------------------------------

void write_and_fsync(benchmark::State& state)
{
  const int fd = open("out.tmp", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  for (auto _ : state) {
    benchmark::DoNotOptimize(write(fd, line.data(), line.size()));
    fsync(fd);
  }
  close(fd);
}
BENCHMARK(write_and_fsync)->Unit(benchmark::kMicrosecond)->UseRealTime();

// --- reading a file of lines ------------------------------------------------------------

constexpr const char* input = "in.tmp";
constexpr int input_lines = 1'000'000;

void make_input()
{
  static bool done = false;
  if (done) return;
  std::FILE* f = std::fopen(input, "w");
  for (int i = 0; i < input_lines; ++i)
    std::print(f, "2026-12-08T10:15:30.{:06} sensor={} value={}\n", i, i % 5000, 20.0 + i % 100 / 8.0);
  std::fclose(f);
  done = true;
}

// Evicts the file from the page cache, so the next read really goes to the disk.
void drop_from_page_cache()
{
  const int fd = open(input, O_RDONLY);
  fsync(fd);
  posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
  close(fd);
}

// memchr() is vectorized by the C library: the benchmark should measure the reading, not this.
std::size_t count_lines(std::string_view text)
{
  std::size_t n = 0;
  const char* p = text.data();
  const char* const end = p + text.size();
  while ((p = static_cast<const char*>(std::memchr(p, '\n', static_cast<std::size_t>(end - p)))) != nullptr) {
    ++n;
    ++p;
  }
  return n;
}

void finish(benchmark::State& state)
{
  struct stat st;
  stat(input, &st);
  state.SetBytesProcessed(state.iterations() * st.st_size);
}

void read_getline(benchmark::State& state)
{
  make_input();
  for (auto _ : state) {
    std::ifstream in(input);
    std::string text;
    std::size_t n = 0;
    while (std::getline(in, text)) ++n;
    benchmark::DoNotOptimize(n);
  }
  finish(state);
}
BENCHMARK(read_getline)->Unit(benchmark::kMillisecond);

void read_fgets(benchmark::State& state)
{
  make_input();
  for (auto _ : state) {
    std::FILE* f = std::fopen(input, "r");
    char text[256];
    std::size_t n = 0;
    while (std::fgets(text, sizeof(text), f) != nullptr) ++n;
    std::fclose(f);
    benchmark::DoNotOptimize(n);
  }
  finish(state);
}
BENCHMARK(read_fgets)->Unit(benchmark::kMillisecond);

void read_blocks(benchmark::State& state)
{
  make_input();
  std::vector<char> block(static_cast<std::size_t>(state.range(0)));
  for (auto _ : state) {
    const int fd = open(input, O_RDONLY);
    std::size_t n = 0;
    for (ssize_t got; (got = read(fd, block.data(), block.size())) > 0;)
      n += count_lines({block.data(), static_cast<std::size_t>(got)});
    close(fd);
    benchmark::DoNotOptimize(n);
  }
  finish(state);
}
BENCHMARK(read_blocks)->Arg(1 << 9)->Arg(1 << 12)->Arg(1 << 16)->Arg(1 << 20)->Arg(1 << 24)->Unit(benchmark::kMillisecond);

void read_mmap(benchmark::State& state)
{
  make_input();
  for (auto _ : state) {
    const int fd = open(input, O_RDONLY);
    struct stat st;
    fstat(fd, &st);
    const auto size = static_cast<std::size_t>(st.st_size);
    void* base = mmap(nullptr, size, PROT_READ, MAP_PRIVATE | static_cast<int>(state.range(0)), fd, 0);
    benchmark::DoNotOptimize(count_lines({static_cast<const char*>(base), size}));
    munmap(base, size);
    close(fd);
  }
  finish(state);
}
BENCHMARK(read_mmap)->Arg(0)->Arg(MAP_POPULATE)->Unit(benchmark::kMillisecond);

// the same two, with the file evicted from the page cache before every run
void cold_read_blocks(benchmark::State& state)
{
  make_input();
  std::vector<char> block(1 << 16);
  for (auto _ : state) {
    state.PauseTiming();
    drop_from_page_cache();
    state.ResumeTiming();
    const int fd = open(input, O_RDONLY);
    std::size_t n = 0;
    for (ssize_t got; (got = read(fd, block.data(), block.size())) > 0;)
      n += count_lines({block.data(), static_cast<std::size_t>(got)});
    close(fd);
    benchmark::DoNotOptimize(n);
  }
  finish(state);
}
BENCHMARK(cold_read_blocks)->Unit(benchmark::kMillisecond)->UseRealTime();

void cold_read_mmap(benchmark::State& state)
{
  make_input();
  for (auto _ : state) {
    state.PauseTiming();
    drop_from_page_cache();
    state.ResumeTiming();
    const int fd = open(input, O_RDONLY);
    struct stat st;
    fstat(fd, &st);
    const auto size = static_cast<std::size_t>(st.st_size);
    void* base = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
    benchmark::DoNotOptimize(count_lines({static_cast<const char*>(base), size}));
    munmap(base, size);
    close(fd);
  }
  finish(state);
}
BENCHMARK(cold_read_mmap)->Unit(benchmark::kMillisecond)->UseRealTime();

// --- sending over the network: one system call per message, or one per batch ---------
// UDP over loopback, 64-byte datagrams, 32 per round. Both variants drain the receiver with
// the same recvmmsg() call, so the difference is only the way the messages are sent.

constexpr std::size_t datagram_bytes = 64;
constexpr std::size_t datagrams_per_round = 32;

struct loopback_pair {
  int rx = socket(AF_INET, SOCK_DGRAM, 0);
  int tx = socket(AF_INET, SOCK_DGRAM, 0);
  loopback_pair()
  {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(rx, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));   // port chosen by the kernel
    socklen_t len = sizeof(addr);
    getsockname(rx, reinterpret_cast<sockaddr*>(&addr), &len);
    connect(tx, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
  }
  loopback_pair(const loopback_pair&) = delete;
  loopback_pair& operator=(const loopback_pair&) = delete;
  ~loopback_pair()
  {
    close(rx);
    close(tx);
  }
  void drain(std::size_t expected) const
  {
    static std::array<std::array<char, datagram_bytes>, datagrams_per_round> buffers;
    std::array<iovec, datagrams_per_round> iov;
    std::array<mmsghdr, datagrams_per_round> msgs{};
    for (std::size_t i = 0; i < datagrams_per_round; ++i) {
      iov[i] = {buffers[i].data(), datagram_bytes};
      msgs[i].msg_hdr.msg_iov = &iov[i];
      msgs[i].msg_hdr.msg_iovlen = 1;
    }
    std::size_t got = 0;
    while (got < expected) {
      const int n = recvmmsg(rx, msgs.data(), static_cast<unsigned>(expected - got), 0, nullptr);
      if (n <= 0) break;
      got += static_cast<std::size_t>(n);
    }
  }
};

void send_per_message(benchmark::State& state)
{
  const loopback_pair net;
  std::array<char, datagram_bytes> message{};
  for (auto _ : state) {
    for (std::size_t i = 0; i < datagrams_per_round; ++i) send(net.tx, message.data(), message.size(), 0);
    net.drain(datagrams_per_round);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(datagrams_per_round));
}
BENCHMARK(send_per_message);

void send_batched(benchmark::State& state)
{
  const loopback_pair net;
  std::array<char, datagram_bytes> message{};
  std::array<iovec, datagrams_per_round> iov;
  std::array<mmsghdr, datagrams_per_round> msgs{};
  for (std::size_t i = 0; i < datagrams_per_round; ++i) {
    iov[i] = {message.data(), message.size()};
    msgs[i].msg_hdr.msg_iov = &iov[i];
    msgs[i].msg_hdr.msg_iovlen = 1;
  }
  for (auto _ : state) {
    sendmmsg(net.tx, msgs.data(), datagrams_per_round, 0);
    net.drain(datagrams_per_round);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(datagrams_per_round));
}
BENCHMARK(send_batched);

void send_coalesced(benchmark::State& state)   // the same bytes, in one datagram per round
{
  const loopback_pair net;
  std::array<char, datagram_bytes * datagrams_per_round> message{};
  std::array<char, datagram_bytes * datagrams_per_round> received{};
  for (auto _ : state) {
    send(net.tx, message.data(), message.size(), 0);
    recv(net.rx, received.data(), received.size(), 0);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(datagrams_per_round));
}
BENCHMARK(send_coalesced);

}  // namespace
