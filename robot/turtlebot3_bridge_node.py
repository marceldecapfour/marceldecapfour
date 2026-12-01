#!/usr/bin/env python3
"""Pont WiFi TurtleBot3 -> ESP32-C6-Touch-AMOLED-2.16.

ROS 1 (Noetic, Raspberry Pi du TurtleBot3). Sert un socket TCP (defaut 0.0.0.0:8888)
auquel l'ESP32 se connecte, et lui pousse : /battery_state, /scan (sous-echantillonne),
/rosout, plus un heartbeat. Trames SLIP identiques au firmware ESP32.
"""

import socket
import struct
import threading
import time

import rospy
from sensor_msgs.msg import BatteryState, LaserScan
from rosgraph_msgs.msg import Log

SLIP_END = 0xC0
SLIP_ESC = 0xDB
SLIP_ESC_END = 0xDC
SLIP_ESC_ESC = 0xDD

MSG_BATT = 0x01
MSG_SCAN = 0x02
MSG_LOG = 0x03
MSG_HB = 0x04
SCAN_RANGE_INF = 0xFFFF


def crc8(data):
    crc = 0
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = ((crc << 1) ^ 0x07) & 0xFF if (crc & 0x80) else (crc << 1) & 0xFF
    return crc


def slip_encode(msg_type, payload):
    body = bytes([msg_type]) + struct.pack("<H", len(payload)) + payload
    frame = body + bytes([crc8(body)])
    out = bytearray([SLIP_END])
    for b in frame:
        if b == SLIP_END:
            out += bytes([SLIP_ESC, SLIP_ESC_END])
        elif b == SLIP_ESC:
            out += bytes([SLIP_ESC, SLIP_ESC_ESC])
        else:
            out.append(b)
    out.append(SLIP_END)
    return bytes(out)


class Bridge:
    def __init__(self):
        self.port = rospy.get_param("~port", 8888)
        self.max_points = int(rospy.get_param("~max_points", 180))
        self.batt_topic = rospy.get_param("~battery_topic", "/battery_state")
        self.scan_topic = rospy.get_param("~scan_topic", "/scan")
        self.log_topic = rospy.get_param("~log_topic", "/rosout")
        self.client = None
        self.lock = threading.Lock()
        self.last_batt = None

        rospy.Subscriber(self.batt_topic, BatteryState, self.on_batt, queue_size=2)
        rospy.Subscriber(self.scan_topic, LaserScan, self.on_scan, queue_size=1)
        rospy.Subscriber(self.log_topic, Log, self.on_log, queue_size=20)

        self.server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.server.bind(("0.0.0.0", self.port))
        self.server.listen(1)
        rospy.loginfo("Bridge TCP en ecoute sur 0.0.0.0:%d", self.port)
        threading.Thread(target=self.accept_loop, daemon=True).start()
        threading.Thread(target=self.hb_loop, daemon=True).start()

    def accept_loop(self):
        while not rospy.is_shutdown():
            conn, addr = self.server.accept()
            rospy.loginfo("ESP32 connectee: %s", addr)
            with self.lock:
                if self.client is not None:
                    try:
                        self.client.close()
                    except OSError:
                        pass
                self.client = conn
            if self.last_batt is not None:
                self.send_batt(*self.last_batt)

    def hb_loop(self):
        while not rospy.is_shutdown():
            time.sleep(1.0)
            self.send(MSG_HB, struct.pack("<I", int(time.time())))

    def send(self, msg_type, payload):
        with self.lock:
            c = self.client
        if c is None:
            return
        try:
            c.sendall(slip_encode(msg_type, payload))
        except OSError:
            with self.lock:
                if self.client is c:
                    self.client = None
            rospy.logwarn("ESP32 deconnectee")

    def on_batt(self, msg):
        pct = max(0, min(100, int(round(msg.percentage * 100.0)))) if msg.percentage == msg.percentage else 0
        charging = 1 if msg.power_supply_status in (BatteryState.POWER_SUPPLY_STATUS_CHARGING,) else 0
        self.last_batt = (msg.voltage, pct, charging)
        self.send_batt(msg.voltage, pct, charging)

    def send_batt(self, voltage, pct, charging):
        self.send(MSG_BATT, struct.pack("<fBB", float(voltage), pct, charging))

    def on_scan(self, msg):
        ranges = list(msg.ranges)
        n = len(ranges)
        step = max(1, n // self.max_points)
        sel = ranges[::step][: self.max_points]
        data = struct.pack("<H", len(sel))
        data += struct.pack("<ffff", msg.angle_min, msg.angle_increment, msg.range_min, msg.range_max)
        for r in sel:
            if r != r or r <= 0.0 or r >= msg.range_max:
                data += struct.pack("<H", SCAN_RANGE_INF)
            else:
                data += struct.pack("<H", min(0xFFFE, int(r * 1000.0)))
        self.send(MSG_SCAN, data)

    def on_log(self, msg):
        text = msg.msg
        if len(text) > 160:
            text = text[:157] + "..."
        payload = bytes([msg.level]) + struct.pack("<H", len(text)) + text.encode("utf-8", "replace")
        self.send(MSG_LOG, payload)


def main():
    rospy.init_node("turtlebot3_bridge")
    Bridge()
    rospy.spin()


if __name__ == "__main__":
    main()
