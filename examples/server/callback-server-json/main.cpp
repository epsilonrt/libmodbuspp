/**
 * @brief libmodbuspp callback-server-json example
 *
 * Shows how to use a callback function to handle read messages from the input 
 * registers. The values returned are purely dummy, they correspond to the value 
 * of a counter which is incremented each time a register is read.
 * 
 * the MODBUS server is configured from a JSON file
 *
 * @code
 * callback-server-json ../callback-server-tcp.json
 * @endcode
 *
 * Once the server has started you can test it with mbpoll :
 *
 * @code
    $ mbpoll -mtcp -p1502 -a10 -t3 -c4 localhost -1
    mbpoll 1.4-12 - FieldTalk(tm) Modbus(R) Master Simulator
    Copyright © 2015-2019 Pascal JEAN, https://github.com/epsilonrt/mbpoll
    This program comes with ABSOLUTELY NO WARRANTY.
    This is free software, and you are welcome to redistribute it
    under certain conditions; type 'mbpoll -w' for details.

    Protocol configuration: Modbus TCP
    Slave configuration...: address = [10]
                            start reference = 1, count = 4
    Communication.........: localhost, port 1502, t/o 1.00 s, poll rate 1000 ms
    Data type.............: 16-bit register, input register table

    -- Polling slave 10...
    [1]: 	1
    [2]: 	2
    [3]: 	3
    [4]: 	4
 * @endcode
 *
 * Since no address check is performed in the callback function, the program 
 * sends a response regardless of the slave address.
 */
#include <csignal>
#include <thread>
#include <iostream>
#include <modbuspp.h>

using namespace std;
using namespace Modbus;

Server srv; // instantiates new MODBUS Server

/* -----------------------------------------------------------------------------
 * Incoming message handler
 * This function is called each time a MODBUS message is received by the Server
 * class on the backend network (TCP-IP or OSL).
 * Here the function analyzes the message, if it is a message for reading input
 * registers (FC 4), a response is constructed which sends dummy values which
 * are incremented with each reading. The response is sent using the
 * sendRawMessage() function, which automatically completes the message with a
 * header or CRC.
 */
int messageHandler (Message * req, Device * dev) {

  cout << "Receive message, size : " << req->aduSize() << endl;
  if (req->function() == ReadInputRegisters) {
    // the dummy word will be the returned value, incremented after each reading
    static uint16_t dummy = 1;

    // get request parameters
    uint16_t N = req->quantity();

    // build response, see page 16 of MODBUS Application Protocol Specification
    Response rsp (*req); // uses copy constructor to keep transaction id
    rsp.setSize (1); // keep until function code
    if (N < 1 || N > 125) { // the request comes from the network: check it

      rsp.setExceptionCode (IllegalDataValue);
    }
    else {

      rsp.setByteCount (N * 2);
      for (uint16_t i = 0; i < N; i++) { // from the first value of the response

        rsp.setRegisterValue (i, dummy++);
      }
    }

    return dev->sendRawMessage (rsp, true);
  }
  return 0;
}

// Set by CTRL+C or by kill
volatile sig_atomic_t stopRequested = 0;

// -----------------------------------------------------------------------------
// Signal trap, triggers during a CTRL+C or if kill is called
// It only sets a flag: the program may be interrupted anywhere, and closing the
// server from here could then crash or block it.
void
sighandler (int) {

  stopRequested = 1;
}

// -----------------------------------------------------------------------------
int main (int argc, char **argv) {

  if (argc < 2) {

    cerr << "Error: the JSON filename must be provided as a parameter on the command line !" << endl;
    cerr << "e.g. : " << argv[0] << " virtual-server-tcp.json" << endl;
    exit (EXIT_FAILURE);
  }

  string  jsonfile = argv[1];

  cout << "Callback Server" << endl;
  // CTRL+C and kill call triggers the trap sighandler()
  signal (SIGINT, sighandler);
  signal (SIGTERM, sighandler);
  cout << "Press CTRL+C to stop... " << endl << endl;

  try {
    cout << "opening " << jsonfile << "..." << endl;
    srv.setConfig (jsonfile, "modbuspp-server");
    srv.setMessageCallback (messageHandler);

    if (srv.open ()) { // open a connection
      cout << "Listening server on " <<
           srv.connection() << ":" << srv.settings() << "..." << endl << endl;

      srv.run();
      while (!stopRequested && srv.isOpen()) {

        // std::this_thread::yield();
        std::this_thread::sleep_for (std::chrono::milliseconds (200));
      }

      srv.close();
      cout << "everything was closed." << endl << "Have a nice day !" << endl;
      return EXIT_SUCCESS;
    }
  }
  catch (std::exception & e) {

    cerr << "Error: " << e.what() << endl;
  }
  catch (...) {

    cerr << "Unattended exception !" << endl;
  }

  return EXIT_FAILURE;
}
/* ========================================================================== */
