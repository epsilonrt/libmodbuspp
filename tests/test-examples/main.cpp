// Runs the programs of the directory examples, as a user would do, and checks
// their results. The test plays the slave or the master at the other end.
//   test-examples tcp|rtu <directory of the programs> <directory examples>
// This test code is in the public domain.
#include <modbuspp.h>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#include <sys/wait.h>
#endif
#include "../serial-line.h"

using namespace Modbus;

static std::string bin, src;

static std::string readFile (const std::string & name) {
  std::ifstream f (name.c_str(), std::ios::binary);
  std::ostringstream s;

  CHECK (f);
  s << f.rdbuf();
  return s.str();
}

// A copy of a JSON file of the examples, with another serial port
static std::string jsonFile (const std::string & name, const std::string & port = "") {
  std::string text = readFile (src + "/" + name);
  const std::string copy ("test-examples.json");

  if (!port.empty()) {
    size_t pos = std::string::npos;
    for (const char * dev : { "\"/dev/tnt0\"", "\"/dev/tnt1\"", "\"/dev/ttyUSB0\"" }) {
      pos = text.find (dev);
      if (pos != std::string::npos) {
        text.replace (pos, std::string (dev).size(), "\"" + port + "\"");
        break;
      }
    }
    CHECK (pos != std::string::npos);
  }
  std::ofstream f (copy.c_str(), std::ios::binary);
  f << text;
  CHECK (f.flush());
  return copy;
}

// CHECK() leaves the test at once: the program must not stay behind, with its ports
#ifdef _WIN32
static HANDLE child = NULL;
#else
static pid_t child = 0;
#endif

static void killChild () {
  if (child) {
#ifdef _WIN32
    TerminateProcess (child, 1);
#else
    kill (child, SIGKILL);
#endif
  }
}

// A program of the examples, which writes in a file
class Program {
  public:
    Program (const std::string & name, const std::vector<std::string> & args) :
      name (name), log ("test-examples.log"), running (true) {
#ifdef _WIN32
      const std::string path (bin + "/" + name + ".exe");
      std::string line ("\"" + path + "\"");
      SECURITY_ATTRIBUTES sa = { sizeof (sa), NULL, TRUE };
      STARTUPINFOA si = STARTUPINFOA();

      for (const std::string & a : args) {
        line += " \"" + a + "\"";
      }
      HANDLE out = CreateFileA (log.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
      CHECK (out != INVALID_HANDLE_VALUE);
      si.cb = sizeof (si);
      si.dwFlags = STARTF_USESTDHANDLES;
      si.hStdOutput = si.hStdError = out;
      CHECK (CreateProcessA (path.c_str(), &line[0], NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi));
      CloseHandle (out);
      child = pi.hProcess;
#else
      const std::string path (bin + "/" + name);
      std::vector<char *> argv;

      argv.push_back (const_cast<char *> (path.c_str()));
      for (const std::string & a : args) {
        argv.push_back (const_cast<char *> (a.c_str()));
      }
      argv.push_back (NULL);
      std::cout << std::flush;
      pid = fork();
      CHECK (pid >= 0);
      if (pid == 0) {
        int out = open (log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);

        dup2 (out, 1);
        dup2 (out, 2);
        execv (path.c_str(), argv.data());
        _exit (127);
      }
      child = pid;
#endif
    }

    // Waits for the end of the program, stopped after 15 s. Returns its exit code
    int wait () {
      int code = -1;

      child = 0;
#ifdef _WIN32
      DWORD value = 0;

      if (WaitForSingleObject (pi.hProcess, 15000) == WAIT_OBJECT_0) {
        GetExitCodeProcess (pi.hProcess, &value);
        code = value;
      }
      else {
        TerminateProcess (pi.hProcess, 1);
        WaitForSingleObject (pi.hProcess, 5000);
      }
      CloseHandle (pi.hProcess);
      CloseHandle (pi.hThread);
#else
      int status = 0;
      pid_t done = 0;

      for (int i = 0; i < 1500 && (done = waitpid (pid, &status, WNOHANG)) == 0; i++) {
        std::this_thread::sleep_for (std::chrono::milliseconds (10));
      }
      if (done == pid && WIFEXITED (status)) {
        code = WEXITSTATUS (status);
      }
      else if (done == 0) {
        std::cerr << name << " does not stop" << std::endl;
        kill (pid, SIGKILL);
        waitpid (pid, &status, 0);
      }
#endif
      running = false;
      return code;
    }

    // Stops a server, as CTRL+C does
    void stop () {
#ifdef _WIN32
      // Windows has no equivalent of SIGTERM for another program
      TerminateProcess (pi.hProcess, 0);
      wait();
#else
      kill (pid, SIGTERM);
      const int code = wait();
      expect ("Have a nice day");
      CHECK (code == 0);
#endif
    }

    // Checks that the program wrote this text
    void expect (const std::string & text) const {
      const std::string out (readFile (log));

      if (out.find (text) == std::string::npos) {
        std::cerr << name << ": \"" << text << "\" not found in:" << std::endl << out << std::endl;
        std::exit (EXIT_FAILURE);
      }
    }

    ~Program () {
      CHECK (!running);
    }

  private:
    Program (const Program &);
    Program & operator= (const Program &);
    std::string name;
    std::string log;
    bool running;
#ifdef _WIN32
    PROCESS_INFORMATION pi;
#else
    pid_t pid;
#endif
};

// The server needs some time to start
static void openWhenReady (Master & mb, Slave & slv) {
  uint16_t value;

  for (int i = 0; i < 40; i++) {
    if (mb.open()) {
      if (slv.readInputRegisters (1, &value) == 1) {
        return;
      }
      mb.close();
    }
    std::this_thread::sleep_for (std::chrono::milliseconds (100));
  }
  std::cerr << "The example does not respond: " << Device::lastError() << std::endl
            << readFile ("test-examples.log") << std::endl;
  std::exit (EXIT_FAILURE);
}

static void checkClock (Slave & slv) {
  Data<int32_t> offset, zero (0);
  uint16_t t[8] = { 0 };

  // UTC time, without daylight saving time
  CHECK (slv.writeRegister (1, zero) == 2);
  CHECK (slv.readRegister (1, offset) == 2 && offset.value() == 0);
  CHECK (slv.writeCoil (1, false) == 1);
  std::this_thread::sleep_for (std::chrono::milliseconds (2200)); // updated every second
  CHECK (slv.readInputRegisters (1, t, 8) == 8);

  const time_t now = time (nullptr);
  const struct tm utc = *gmtime (&now);
  const int day = 24 * 3600;
  int diff = (utc.tm_hour * 3600 + utc.tm_min * 60 + utc.tm_sec) - (t[2] * 3600 + t[1] * 60 + t[0]);

  diff = (diff + day) % day;
  if (diff > 3) {
    std::cerr << "clock: " << t[2] << ":" << t[1] << ":" << t[0] << ", " << diff << " s late" << std::endl;
    std::exit (EXIT_FAILURE);
  }
  CHECK (t[5] >= 2026);
}

static void checkCallback (Slave & slv) {
  uint16_t a[3] = { 0 }, b[3] = { 0 };

  // The values increase at each reading
  CHECK (slv.readInputRegisters (1, a, 3) == 3);
  CHECK (slv.readInputRegisters (1, b, 3) == 3);
  CHECK (a[1] == a[0] + 1 && a[2] == a[0] + 2 && b[0] == a[0] + 3);
}

static void checkSimple (Slave & slv) {
  Data<float, EndianBigLittle> f[4];
  uint16_t in[2] = { 0 };
  bool bits[4] = { false };

  CHECK (slv.readRegisters (1, f, 4) > 0);
  CHECK (f[0].value() == 1.5f && f[1].value() == -3.14f && f[2].value() == 5.23e12f && f[3].value() == 1.63e-6f);
  CHECK (slv.readInputRegisters (1, in, 2) == 2 && in[0] == 101 && in[1] == 0x100);
  CHECK (slv.readDiscreteInputs (1, bits, 4) == 4 && !bits[0] && !bits[1] && bits[2] && bits[3]);
}

static void server (const std::string & name, const std::vector<std::string> & args, Net net,
                    const std::string & connection, const std::string & settings, int id,
                    void (*check) (Slave &)) {
  std::cout << name << " " << args.back() << " (" << (net == Tcp ? "tcp" : "rtu") << ")" << std::endl;
  Program p (name, args);
  Master mb (net, connection, settings);
  Slave & slv = mb.addSlave (id);

  openWhenReady (mb, slv);
  check (slv);
  mb.close();
  p.stop();
}

static void testTcp () {
  server ("clock-server", { "-m", "tcp" }, Tcp, "127.0.0.1", "1502", 10, checkClock);
  server ("clock-server-json", { jsonFile ("server/clock-server-json/clock-server-tcp.json") },
          Tcp, "localhost", "1502", 10, checkClock);
  server ("callback-server-json", { jsonFile ("server/callback-server-json/tcp-server.json") },
          Tcp, "localhost", "1502", 7, checkCallback);
  server ("simple-server-json", { jsonFile ("server/simple-server-json/tcp-server.json") },
          Tcp, "localhost", "1502", 10, checkSimple);
}

static void master (const std::string & name, const std::string & arg, const std::vector<std::string> & texts) {
  std::cout << name << std::endl;
  Program p (name, { arg });
  const int code = p.wait();

  for (const std::string & t : texts) {
    p.expect (t);
  }
  CHECK (code == 0);
}

static void checkRouter (Slave & slv) {
  uint16_t in[6] = { 0 };
  Data<float, EndianBigLittle> f (12.5f), g;

  // Values of the slave behind the router, not of the router itself
  CHECK (slv.readInputRegisters (1, in, 6) == 6 && in[0] == 10132 && in[5] == 6);
  CHECK (slv.writeRegister (3, f) == 2);
  CHECK (slv.readRegister (3, g) == 2 && g.value() == 12.5f);
}

static void testRtu () {
  SerialLine line;
  const std::string port (line.port (1));

  {
    // read-coils uses another speed than the others
    Server srv (Rtu, line.port (0), "19200E1");
    BufferedSlave & s = srv.addSlave (8);

    s.setBlock (Coil, 5);
    s.setBlock (InputRegister, 1);
    s.writeCoil (2, true);
    s.writeCoil (5, true);
    CHECK (srv.open() && srv.run());
    master ("read-coils", port, { "coils: 01001" });
    srv.close();
  }
  {
    Server srv (Rtu, line.port (0), "38400E1");
    BufferedSlave & s = srv.addSlave (33);
    const uint16_t in[] = { 10132, 10133, 2150, 4, 5, 6 };
    Data<float, EndianBigLittle> f[4], v;

    f[0] = 1.5;
    f[1] = -2.25;
    f[2] = 1000;
    f[3] = 0.125;
    s.setBlock (InputRegister, 6);
    s.setBlock (HoldingRegister, 8);
    s.writeInputRegisters (1, in, 6);
    s.writeRegisters (1, f, 4);
    CHECK (srv.open() && srv.run());

    master ("read-input-registers", port, { "R0=10132", "R1=10133" });
    master ("read-holding-data", port, { "R0=1.5", "R1=-2.25", "R2=1000", "R3=0.125" });
    master ("report-slave-id", port, { "Status: On" });
    master ("rw-holding-json", jsonFile ("master/rw-holding-json/master.json", port),
    { "R1=-2.25", "Registers have been correctly written", "8 restored registers" });
    CHECK (s.readRegister (3, v) == 2 && v.value() == -2.25f);
    master ("write-holding-data", port, { "8 registers written" });
    CHECK (s.readRegister (3, v) == 2 && v.value() == 1010.7f);

    // The slave is behind the routers
    server ("router-simple", { "-P", port }, Tcp, "127.0.0.1", "1502", 33, checkRouter);
    server ("router-json", { jsonFile ("router/router-json/router-tcp-rs232.json", port) },
            Tcp, "localhost", "1502", 33, checkRouter);
    CHECK (s.readRegister (3, v) == 2 && v.value() == 12.5f);
    srv.close();
  }

  server ("clock-server", { "-m", "rtu", "-c", port, "-s", "38400E1" },
          Rtu, line.port (0), "38400E1", 10, checkClock);
  server ("clock-server-json", { jsonFile ("server/clock-server-json/clock-server-virtual.json", port) },
          Rtu, line.port (0), "38400E1", 10, checkClock);
  server ("callback-server-json", { jsonFile ("server/callback-server-json/rtu-server.json", port) },
          Rtu, line.port (0), "38400E1", 7, checkCallback);
}

int main (int argc, char ** argv) {
  CHECK (argc == 4);
  std::atexit (killChild);
  bin = argv[2];
  src = argv[3];
  if (std::string (argv[1]) == "tcp") {
    testTcp();
  }
  else {
    testRtu();
  }
  return 0;
}
