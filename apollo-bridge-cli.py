#!/usr/bin/env python3
"""
Apollo Bridge CLI — sends commands to the ApolloBridge VST3 plugin.

Usage:
    # Channel control
    python apollo-bridge-cli.py mute:1              # Mute current track
    python apollo-bridge-cli.py solo:1              # Solo current track
    python apollo-bridge-cli.py volume:0.75         # Set volume to 75%
    python apollo-bridge-cli.py pan:0.3             # Pan 30% left
    python apollo-bridge-cli.py name:Drums          # Rename track

    # MIDI injection
    python apollo-bridge-cli.py midi:note:60:100:240   # Play C4, vel 100, 240 samples
    python apollo-bridge-cli.py midi:note:64:80:480:1   # Play E4 on ch 1
    python apollo-bridge-cli.py midi:cc:7:100           # Set volume CC to 100
    python apollo-bridge-cli.py midi:program:0          # Program change to 0

    # File watcher
    python apollo-bridge-cli.py watch:start:C:\path\to\folder   # Watch for new audio
    python apollo-bridge-cli.py watch:stop                       # Stop watching
    python apollo-bridge-cli.py watch:status                     # Report found files

    # System
    python apollo-bridge-cli.py ping                  # Heartbeat check
"""
import socket
import sys

HOST = "127.0.0.1"
PORT = 19001

def send_command(cmd: str) -> str:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.settimeout(5)
        s.connect((HOST, PORT))
        s.sendall((cmd + "\n").encode())
        return "sent"

def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)

    cmd = " ".join(sys.argv[1:])
    try:
        send_command(cmd)
        print(f"Sent: {cmd}")
    except ConnectionRefusedError:
        print(f"ApolloBridge not running on {HOST}:{PORT}")
        print("Make sure the VST3 plugin is loaded in Studio One")
        sys.exit(1)
    except Exception as e:
        print(f"Error: {e}")
        sys.exit(1)

if __name__ == "__main__":
    main()