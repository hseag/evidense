# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: © 2025 HSE AG, <opensource@hseag.com>

import queue
import shlex
import socket
import threading
import time

import serial
import serial.tools.list_ports

from .channel import Channel
from .constants import (
    AutoMeasurementResult,
    AutoMeasurementProgress,
    DictKeys,
    Error,
    Index,
    Selftest,
    TypeOf,
    USB,
)
from .singlemeasurement import SingleMeasurement

class LevellingChannelResult:
    def __init__(self, result, current, amplificationSample, amplificationReference):
        self.result                 = result
        self.current                = current
        self.amplificationSample    = amplificationSample
        self.amplificationReference = amplificationReference
        
    def __repr__(self):
        return "result:{} current:{} amplificationSample:{} amplificationReference:{}".format(self.result, self.current, self.amplificationSample, self.amplificationReference)
        
    def to_json(self):
        ret = {}
        ret[DictKeys.LEVELLING_RESULT]             = self.result
        ret[DictKeys.LEVELLING_CURRENT]            = self.current
        ret[DictKeys.LEVELLING_AMPLIFIERSAMPLE]    = self.amplificationSample
        ret[DictKeys.LEVELLING_AMPLIFIERREFERENCE] = self.amplificationReference
        return ret
        
class LevellingResult:
    def __init__(self, channel230, channel260, channel280, channel340):
        self.channel230 = channel230
        self.channel260 = channel260
        self.channel280 = channel280
        self.channel340 = channel340

    def __repr__(self):
    	return "230:{} 260:{} 280:{} 340:{}".format(self.channel230, self.channel260, self.channel280, self.channel340)
        
    def to_json(self):
        ret = {}
        ret[DictKeys.CH_230] = self.channel230.to_json()
        ret[DictKeys.CH_260] = self.channel260.to_json()
        ret[DictKeys.CH_280] = self.channel280.to_json()
        ret[DictKeys.CH_340] = self.channel340.to_json()
        return ret

class SelfttestResult:
    def __init__(self, result):
        self.result = result
        
    def has_problems(self):
        return self.result != 0

    def has_problems_with_iled_230(self):
        return bool(self.result & Selftest.ILED_230)
        
    def has_problems_with_iled_260(self):
        return bool(self.result & Selftest.ILED_260)
        
    def has_problems_with_iled_280(self):
        return bool(self.result & Selftest.ILED_280)

    def has_problems_with_iled_340(self):
        return bool(self.result & Selftest.ILED_340)

    def has_problems_with_sample_230(self): 
        return bool(self.result & Selftest.SAMPLE_230)
        
    def has_problems_with_sample_260(self): 
        return bool(self.result & Selftest.SAMPLE_260)
        
    def has_problems_with_sample_280(self): 
        return bool(self.result & Selftest.SAMPLE_280)
        
    def has_problems_with_sample_340(self): 
        return bool(self.result & Selftest.SAMPLE_340)
        
    def has_problems_with_reference_230(self):
        return bool(self.result & Selftest.REFERENCE_230)
        
    def has_problems_with_reference_260(self):
        return bool(self.result & Selftest.REFERENCE_260)
        
    def has_problems_with_reference_280(self):
        return bool(self.result & Selftest.REFERENCE_280)
        
    def has_problems_with_reference_340(self):
        return bool(self.result & Selftest.REFERENCE_340)

    def has_problems_with_reference(self):
        return bool(self.result & Selftest.REFERENCE)
        
    def has_problems_with_sample(self):
        return bool(self.result & Selftest.SAMPLE)
        
    def has_problems_with_split_ratio(self):
        return bool(self.result & Selftest.SPLITRATIO)
        
    def has_problems_with_levelling_230(self):
        return bool(self.result & Selftest.LEVELLING_230)
        
    def to_json(self):
        ret = {}
        ret[DictKeys.SELFTEST_RESULT] = self.result
        return ret


class DeviceEvent:
    """Base class for asynchronous events received from an eviDense device."""

    def __init__(self, raw):
        self.raw = raw

    @classmethod
    def from_protocol(cls, raw, parts):
        if len(parts) == 6 and parts[1:2] == ["A"]:
            try:
                return RawMeasurementEvent(raw, *map(int, parts[2:]))
            except ValueError:
                pass
        elif len(parts) == 4 and parts[1:2] == ["U"]:
            try:
                return AutoMeasurementEvent(
                    raw,
                    AutoMeasurementProgress(int(parts[2])),
                    AutoMeasurementResult(int(parts[3])),
                )
            except ValueError:
                pass
        return UnknownDeviceEvent(raw, parts[1] if len(parts) > 1 else None, parts[2:])

    def __repr__(self):
        return "DeviceEvent(raw={!r})".format(self.raw)


class RawMeasurementEvent(DeviceEvent):
    """Raw voltage and LED-current data from a ``* A`` event."""

    def __init__(self, raw, voltage_sample, voltage_reference, voltage_ref, current_led):
        super().__init__(raw)
        self.voltage_sample = voltage_sample
        self.voltage_reference = voltage_reference
        self.voltage_ref = voltage_ref
        self.current_led = current_led

    def __repr__(self):
        return (
            "RawMeasurementEvent(voltage_sample={!r}, voltage_reference={!r}, "
            "voltage_ref={!r}, current_led={!r})"
        ).format(
            self.voltage_sample,
            self.voltage_reference,
            self.voltage_ref,
            self.current_led,
        )


class AutoMeasurementEvent(DeviceEvent):
    """Progress update of the automatic measurement from a ``* U`` event."""

    def __init__(self, raw, progress, result):
        super().__init__(raw)
        self.progress = progress
        self.result = result

    def __repr__(self):
        return "AutoMeasurementEvent(progress={!r}, result={!r})".format(
            self.progress,
            self.result,
        )


class UnknownDeviceEvent(DeviceEvent):
    """An event type not yet modelled by the Python API."""

    def __init__(self, raw, event_type, values):
        super().__init__(raw)
        self.type = event_type
        self.values = tuple(values)

    def __repr__(self):
        return "UnknownDeviceEvent(type={!r}, values={!r})".format(self.type, self.values)


class AutoMeasurementStatus:
    """Current progress marker and result of the automatic measurement."""

    def __init__(self, progress, result):
        self.progress = AutoMeasurementProgress(progress)
        self.result = AutoMeasurementResult(result)

    def __repr__(self):
        return "AutoMeasurementStatus(progress={!r}, result={!r})".format(self.progress, self.result)


class Device:
    """Low-level interface to an eviDense UV Photometer."""

    def __init__(self, device = None):
        """Open a connection to a device.

        Args:
            device: Serial number, ``"SIMULATION"``, or ``None`` to auto-select
                the first matching device.
        """
        self.serial = None
        self._simulation_socket = None
        self._simulation_rx_buffer = bytearray()
        self._command_lock = threading.Lock()
        self._event_queue = queue.Queue()
        self._response_queue = queue.Queue()
        self._reader_stop = threading.Event()
        self._reader_thread = None
        self._command_timeout = 30
        if device == "SIMULATION":
            self.is_simulation = True
            self.device = "SOCKET"
        else:
            self.is_simulation = False
            self.device = self.find_device(device)
            if self.device is None:
                raise Exception("eviDense Module not found!")
            
            self.serial = serial.Serial(self.device, 115200, timeout=1)
            self.serial.reset_input_buffer()
            self._start_reader()

    def close(self):
        """Close the underlying device connection, if open."""
        self._reader_stop.set()
        if self.is_simulation:
            if self._simulation_socket is not None:
                try:
                    # Closing a socket from another thread does not reliably
                    # unblock recv() on every platform. Shutdown does, so the
                    # reader can finish before _join_reader() waits for it.
                    try:
                        self._simulation_socket.shutdown(socket.SHUT_RDWR)
                    except OSError:
                        pass
                    self._simulation_socket.close()
                finally:
                    self._simulation_socket = None
            self._simulation_rx_buffer = bytearray()
        elif self.serial is not None:
            # Do not close a Windows COM handle while the reader thread is in
            # readline(); cancel the pending read and wait for that thread.
            try:
                self.serial.cancel_read()
            except (AttributeError, serial.SerialException):
                pass
        self._join_reader()
        if not self.is_simulation and self.serial is not None:
            try:
                self.serial.close()
            finally:
                self.serial = None

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        self.close()
        return False

    def find_device(self, device = None):
        """Find the serial port of a matching eviDense device."""
        ports = serial.tools.list_ports.comports()
        for p in ports:
            if p.vid == USB.VID and p.pid == USB.PID and (device == None or device == p.serial_number):
                 return p.device
        return

    def error2text(self, error):
        if error == Error.OK:
            return "OK"
        elif error == Error.UNKNOWN_COMMAND:
            return "Unknown command"
        elif error == Error.INVALID_PARAMETER:
            return "Invalid parameter"
        elif error == Error.TIMEOUT:
            return "Timeout"
        elif error == Error.SREC_FLASH_WRITE_ERROR:
            return "SREC Flash write error"
        elif error == Error.SREC_UNSUPPORTED_TYPE:
            return "SREC Unsupported type"
        elif error == Error.SREC_INVALID_CRC:
            return "SREC Invalid crc"
        elif error == Error.SREC_INVALID_STRING:
            return "SREC Invalid string"
        elif error == Error.LEVELLING_FAILED:
            return "levelling failed"
        else:
            return "?"

    def command(self, tx):
        with self._command_lock:
            try:
                if self.is_simulation:
                    self._ensure_simulation_connection()
                    self._simulation_socket.sendall((":" + tx + "\n").encode())
                else:
                    if self.serial is None:
                        raise Exception("Device connection is closed!")
                    self.serial.write((":" + tx + "\n").encode())
                response = self._wait_for_response()
            except BaseException:
                self.close()
                raise
            if response[0] == "E":
                raise Exception("Response of TX:{} has an error: ({}) {}!".format(
                    tx, response, self.error2text(int(response[1]))
                ))
            return response

    def _ensure_simulation_connection(self):
        if self._simulation_socket is not None:
            return

        self._simulation_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self._simulation_socket.settimeout(1)
        self._simulation_socket.connect(("localhost", 5000))
        self._simulation_rx_buffer = bytearray()
        self._start_reader()

    def _simulation_readline(self):
        while True:
            newline_index = self._simulation_rx_buffer.find(b"\n")
            if newline_index >= 0:
                line = bytes(self._simulation_rx_buffer[: newline_index + 1])
                del self._simulation_rx_buffer[: newline_index + 1]
                return line

            chunk = self._simulation_socket.recv(1024)
            if not chunk:
                return b""
            self._simulation_rx_buffer.extend(chunk)

    def _start_reader(self):
        if self._reader_thread is not None and self._reader_thread.is_alive():
            return
        self._reader_stop.clear()
        self._reader_thread = threading.Thread(
            target=self._reader_loop,
            name="eviDense reader",
            daemon=True,
        )
        self._reader_thread.start()

    def _join_reader(self):
        if self._reader_thread is None:
            return
        if self._reader_thread is not threading.current_thread():
            self._reader_thread.join(timeout=2)
        self._reader_thread = None

    def _clear_responses(self):
        """Discard responses collected before a connection restart."""
        while True:
            try:
                self._response_queue.get_nowait()
            except queue.Empty:
                return

    def _reader_loop(self):
        while not self._reader_stop.is_set():
            try:
                rx = self._simulation_readline() if self.is_simulation else self.serial.readline()
            except socket.timeout:
                continue
            except (OSError, serial.SerialException) as error:
                if not self._reader_stop.is_set():
                    self._response_queue.put(error)
                return

            if not rx:
                if self.is_simulation:
                    if not self._reader_stop.is_set():
                        self._response_queue.put(Exception("Device connection was closed!"))
                    return
                continue
            if rx[0] != ord(":"):
                self._response_queue.put(Exception("Response did not start with ':' {}!".format(rx)))
                continue

            try:
                parts = shlex.split(rx[1:].decode("utf-8"))
            except (UnicodeDecodeError, ValueError) as error:
                self._response_queue.put(error)
                continue
            if not parts:
                self._response_queue.put(Exception("Empty response received!"))
            elif parts[0] == "*":
                self._event_queue.put(DeviceEvent.from_protocol(
                    rx.decode("utf-8", errors="replace").rstrip(), parts
                ))
            else:
                self._response_queue.put(parts)

    def _wait_for_response(self):
        try:
            response = self._response_queue.get(timeout=self._command_timeout)
        except queue.Empty:
            raise Exception("No response within time!")
        if isinstance(response, Exception):
            raise response
        return response

    def next_event(self, timeout=None):
        """Return the next asynchronous event, or ``None`` after ``timeout`` seconds."""
        try:
            return self._event_queue.get(timeout=timeout)
        except queue.Empty:
            return None

    def poll_events(self):
        """Return all asynchronous events received since the last poll."""
        events = []
        while True:
            try:
                events.append(self._event_queue.get_nowait())
            except queue.Empty:
                return events

    def command_socket(self, tx):
        return self.command(tx)

    def command_serial(self, tx):
        return self.command(tx)

    def get(self, index):
        response = self.command(("V {}").format(index))
        typeof   = self.typeof(index)
        if typeof == TypeOf.STRING:
            return response[1]
        elif typeof == TypeOf.UINT32:
            return int(response[1])
        elif typeof == TypeOf.DOUBLE:
            return float(response[1])
        else:
            return response[1]

    def typeof(self, index):
    	response = self.command(("H {}").format(index))
    	return int(response[1])

    def serial_number(self):
        """Return the device serial number."""
        return self.get(Index.SERIALNUMBER)

    def firmware_version(self):
        """Return the firmware version string."""
        return self.get(Index.VERSION)

    def production_number(self):
        return self.get(Index.PRODUCTIONNUMBER)

    def __repr__(self):
    	return "eviDense Module@{} SN:{} Version:{}".format(self.device, self.serial_number(), self.firmware_version())

    def levelling(self):
        """Run the levelling command and return the raw levelling result."""
        response = self.command("C")
        return LevellingResult(LevellingChannelResult(int(response[1]), int(response[2]), int(response[3]), int(response[4])), 
                               LevellingChannelResult(int(response[5]), int(response[6]), int(response[7]), int(response[8])),
                               LevellingChannelResult(int(response[9]), int(response[10]), int(response[11]), int(response[12])),
                               LevellingChannelResult(int(response[13]), int(response[14]), int(response[15]), int(response[16])))
        
    def baseline(self):
        """Acquire a baseline measurement."""
        response = self.command("G")

        channel230 = Channel(int(response[1]), int(response[2]))
        channel260 = Channel(int(response[3]), int(response[4]))
        channel280 = Channel(int(response[5]), int(response[6]))
        channel340 = Channel(int(response[7]), int(response[8]))
        return SingleMeasurement(channel230, channel260, channel280, channel340)        
        
    def selftest(self):
        """Execute a self-test and return the summary result."""
        response = self.command("Y")
        return SelfttestResult(int(response[1]))
    
        
    def selftest_details_as_json(self):
        """Return detailed self-test values as a JSON-compatible dictionary."""
        def led_as_json(indexILed, indexDarkSample, indexDarkReference, indexSample, indexReference):
            ret = {}
            ret[DictKeys.SELFTEST_ILED]          = self.get(indexILed)
            ret[DictKeys.SELFTEST_DARKSAMPLE]    = self.get(indexDarkSample)
            ret[DictKeys.SELFTEST_DARKREFERENCE] = self.get(indexDarkReference)
            ret[DictKeys.SELFTEST_SAMPLE]        = self.get(indexSample)
            ret[DictKeys.SELFTEST_REFERENCE]     = self.get(indexReference)
            return ret
            
        def amplifiers_as_json():
          ret = {}
          ret[DictKeys.SELFTEST_SPLITRATION230NM]       = self.get(Index.SELFTEST_AMPLIFIER_SPLITRATIO230NM)
          ret[DictKeys.SELFTEST_AMPLIFIER_CURRENT]      = self.get(Index.SELFTEST_AMPLIFIER_CURRENT)
          ret[DictKeys.SELFTEST_AMPLIFIER_SAMPLE1]      = self.get(Index.SELFTEST_AMPLIFIER_SAMPLE1)
          ret[DictKeys.SELFTEST_AMPLIFIER_SAMPLE11]     = self.get(Index.SELFTEST_AMPLIFIER_SAMPLE11)
          ret[DictKeys.SELFTEST_AMPLIFIER_SAMPLE111]    = self.get(Index.SELFTEST_AMPLIFIER_SAMPLE111)
          ret[DictKeys.SELFTEST_AMPLIFIER_REFERENCE1]   = self.get(Index.SELFTEST_AMPLIFIER_REFERENCE1)
          ret[DictKeys.SELFTEST_AMPLIFIER_REFERENCE11]  = self.get(Index.SELFTEST_AMPLIFIER_REFERENCE11)
          ret[DictKeys.SELFTEST_AMPLIFIER_REFERENCE111] = self.get(Index.SELFTEST_AMPLIFIER_REFERENCE111)
          return ret

        ret                           = amplifiers_as_json()
        ret[DictKeys.CH_230]              = led_as_json(Index.SELFTEST_LED230_ILED, Index.SELFTEST_LED230_DARKSAMPLE, Index.SELFTEST_LED230_DARKREFERENCE, Index.SELFTEST_LED230_SAMPLE, Index.SELFTEST_LED230_REFERENCE)
        ret[DictKeys.CH_260]              = led_as_json(Index.SELFTEST_LED260_ILED, Index.SELFTEST_LED260_DARKSAMPLE, Index.SELFTEST_LED260_DARKREFERENCE, Index.SELFTEST_LED260_SAMPLE, Index.SELFTEST_LED260_REFERENCE)
        ret[DictKeys.CH_280]              = led_as_json(Index.SELFTEST_LED280_ILED, Index.SELFTEST_LED280_DARKSAMPLE, Index.SELFTEST_LED280_DARKREFERENCE, Index.SELFTEST_LED280_SAMPLE, Index.SELFTEST_LED280_REFERENCE)
        ret[DictKeys.CH_340]              = led_as_json(Index.SELFTEST_LED340_ILED, Index.SELFTEST_LED340_DARKSAMPLE, Index.SELFTEST_LED340_DARKREFERENCE, Index.SELFTEST_LED340_SAMPLE, Index.SELFTEST_LED340_REFERENCE)
        return ret

    def is_cuvette_holder_empty(self):
        """Return ``True`` if the device reports an empty cuvette holder."""
        response = self.command("X")
        return ((int)(response[1]) == 1)

    def measure(self, last = -1):
        """Acquire a measurement or retrieve a previous measurement by index."""
        command = "M"
        if last >= 0:
            command = command + (" {}").format(last)
        response = self.command(command)
              
        channel230 = Channel(int(response[1]), int(response[2]))
        channel260 = Channel(int(response[3]), int(response[4]))
        channel280 = Channel(int(response[5]), int(response[6]))
        channel340 = Channel(int(response[7]), int(response[8]))
        return SingleMeasurement(channel230, channel260, channel280, channel340)
    
    def last_measurements(self):
        """Retrieve the last acquired measurements."""
        measurements = []
        i = 0
        while True:
            try:
                measurement = self.measure(i)
                measurements.append(measurement)
                i += 1
            except Exception:
                break
        return measurements

    def auto_measure_start(self, wait_before_measurement_ms=None, auto_off_timeout_ms=None, events_enabled=True):
        """Start automatic measurement, optionally suppressing asynchronous progress events."""

        if not isinstance(events_enabled, bool):
            raise ValueError("events_enabled must be a boolean")
        if (wait_before_measurement_ms is None) != (auto_off_timeout_ms is None):
            raise ValueError("Both wait_before_measurement_ms and auto_off_timeout_ms must be provided or both must be None.")

        if wait_before_measurement_ms is None:
            wait_before_measurement_ms = 2000
            auto_off_timeout_ms = 60000
        command = "U 1 {} {} {}".format(
            wait_before_measurement_ms,
            auto_off_timeout_ms,
            int(events_enabled),
        )
        response = self.command(command)
        if len(response) != 3 or response[0] != "U":
            raise Exception("Unexpected response of TX:{}: {}".format(command, response))
        return AutoMeasurementStatus(int(response[1]), int(response[2]))

    def auto_measure_stop(self):
        """Stop the automatic measurement."""
        command = "U 0"
        response = self.command(command)
        if len(response) != 3 or response[0] != "U":
            raise Exception("Unexpected response of TX:{}: {}".format(command, response))
        return AutoMeasurementStatus(int(response[1]), int(response[2]))

    def auto_measure_status(self):
        command = "U"
        response = self.command(command)
        if len(response) != 3 or response[0] != "U":
            raise Exception("Unexpected response of TX:{}: {}".format(command, response))
        return AutoMeasurementStatus(int(response[1]), int(response[2]))
            
    def verify(self):
        response = self.command("T")
        return ((int)(response[1]) == 1)

    def reboot(self):
        response = self.command("R")

    def erase(self):
        response = self.command("F")
        
    def fwupdate(self, filename):
        with open(filename, 'r') as file:
            self.erase()
            for srecLine in file:
                self.command("S {}".format(srecLine))
            if not self.verify():
                raise Exception("Firmware update failed. Image not valid!")
                
            self.reboot()

            # Reboot intentionally drops USB serial. Stop the reader before the
            # device reset can turn into a response for the next connection.
            self._reader_stop.set()
            
            time.sleep(30.0)
            
            #After a reboot we have to re-open the serial device
            self._join_reader()
            self.serial.close()
            self._clear_responses()
            self.serial = serial.Serial(self.device, 115200, timeout=1)
            self.serial.reset_input_buffer()
            self._start_reader()

            if self.verify():
                raise Exception("Firmware update failed. Image still valid!")
            

    def technical_report(self):
        """Return a combined technical report with levelling and self-test data."""
        result = {}
        result[DictKeys.LEVELLING]        = self.levelling().to_json()
        result[DictKeys.SELFTEST]         = self.selftest().to_json() | self.selftest_details_as_json()
        result[DictKeys.SERIALNUMBER]     = self.serial_number()
        result[DictKeys.FIRMWAREVERSION]  = self.firmware_version()
        result[DictKeys.PRODUCTIONNUMBER] = self.production_number()
        return result

    def logging(self):
        """Read and return all pending log messages from the device."""
        messages = []
        while True:
            try:
                response = self.command("Q")
                messages.append(response[1])
            except Exception:
                break
        return messages
