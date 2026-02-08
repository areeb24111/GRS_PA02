#!/usr/bin/env bash
# setup_ns.sh
# Create two network namespaces (ns_server, ns_client) and a veth pair between them.
# Usage: sudo ./setup_ns.sh
set -euo pipefail

# Clean previous namespaces if they exist (best-effort)
ip netns del ns_server 2>/dev/null || true
ip netns del ns_client 2>/dev/null || true

echo "Creating namespaces..."
ip netns add ns_server
ip netns add ns_client

echo "Creating veth pair..."
ip link add veth0 type veth peer name veth1
ip link set veth0 netns ns_server
ip link set veth1 netns ns_client

echo "Assigning addresses..."
ip netns exec ns_server ip addr add 10.0.0.1/24 dev veth0
ip netns exec ns_client ip addr add 10.0.0.2/24 dev veth1

echo "Bringing interfaces up..."
ip netns exec ns_server ip link set dev veth0 up
ip netns exec ns_client ip link set dev veth1 up
ip netns exec ns_server ip link set lo up
ip netns exec ns_client ip link set lo up

echo "Namespaces and veth pair created. Test with:"
echo "  sudo ip netns exec ns_client ping -c 3 10.0.0.1"

