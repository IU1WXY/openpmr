#!/bin/bash
# The direct line's two ends (the crate's own test program, src/far/lab.rs) in a sealed network: a home and a device, a
# router each, and a lookup network (the lookup library's Testnet) between them, in namespaces with no way out. After
# tools/road-try/lab2.sh. A packet to any other address is dropped and counted: one stray fails the row.
#   far-lab.sh PROGRAM OUTDIR ROW...     PROGRAM: the crate's test binary (cargo test --no-run names it); JOBS=n rows at a time
# Rows, a number behind a dot for the same row again (steady-open.7):
#   steady            two routers that keep a port and drop strangers
#   steady-open       the home's router lets strangers' packets into its own system; whichever end speaks first
#   steady-open-late  the same, the device silent for 9 s, so that the home speaks first
#   away-open         the device's router does so; both-open: both
#   again             three calls, one after the other     again-open: the same behind the open router
#   off               the program as everybody gets it, with a device ticked: not one packet may go out
#   stray             shows that the recorder works
set -euo pipefail
me=$(readlink -f "$0")
if [ "$1" != row ]; then
  prog=$(readlink -f "$1"); out=$2; shift 2
  mkdir -p "$out"; out=$(readlink -f "$out")
  printf '%s\n' "$@" | xargs -P"${JOBS:-1}" -I{} sh -c 'timeout -k 5 300 unshare -rnmpf --mount-proc --kill-child bash "$0" row "$1" "$2" "$3" < /dev/null || echo "FAIL $3: the lab itself stopped"' "$me" "$prog" "$out" {}
  exit
fi
prog=$2; row=$4; log=$3/$row; kind=${row%.*}
mkdir -p "$log"
mount -t tmpfs none /run; mkdir -p /run/netns /run/far
export XTABLES_LOCKFILE=/run/xtables.lock FAR_DIR=/run/far
printf '127.0.0.1 localhost\n' > /run/hosts; echo 'hosts: files' > /run/nss
mount --bind /run/hosts /etc/hosts; mount --bind /run/nss /etc/nsswitch.conf
n() { local ns=$1; shift; ip netns exec "$ns" "$@"; }
be() { local ns=$1 who=$2; shift 2; n "$ns" env FAR_LAB="$who" "$@" "$prog" --exact far::lab::run --ignored --nocapture; }
for x in board prov hr mr pc tab; do
  ip netns add $x; ip -n $x link set lo up
  n $x sh -c 'echo 1 > /proc/sys/net/ipv4/ip_forward; for f in /proc/sys/net/ipv4/conf/*/rp_filter; do echo 0 > $f; done; for f in /proc/sys/net/ipv4/conf/*/send_redirects; do echo 0 > $f; done'
done
for b in mid prv hlan alan; do ip link add $b type bridge; ip link set $b up; done
wire() {
  ip link add "$1-$2" type veth peer name "$2" netns "$1"; ip link set "$1-$2" master "$3" up
  ip -n "$1" addr add "$4" dev "$2"; ip -n "$1" link set "$2" up
}
wire board eth0 mid 36.51.100.53/24; wire hr wan0 mid 36.51.100.1/24; wire mr wan0 prv 36.51.100.2/24
wire prov eth0 mid 36.51.100.54/24; wire prov eth1 prv 36.51.100.54/32
wire hr lan0 hlan 192.168.1.1/24; wire pc eth0 hlan 192.168.1.20/24
wire mr lan0 alan 10.7.0.1/24; wire tab eth0 alan 10.7.0.9/24
ip -n board route add local 20.0.0.0/8 dev lo
ip -n board route add 36.51.100.2 via 36.51.100.54
ip -n prov route add 36.51.100.2 dev eth1; ip -n prov route add default via 36.51.100.53
for r in hr mr; do
  # not neighbours: every packet between the two passes both providers' routers, board and prov
  [ $r = hr ] && up=36.51.100.53 || up=36.51.100.54
  ip -n $r route del 36.51.100.0/24 dev wan0; ip -n $r route add $up dev wan0; ip -n $r route add default via $up
  tc -n $r qdisc add dev wan0 root netem delay 20ms 3ms loss 0.5% limit 5000
  n $r iptables -P FORWARD DROP; n $r iptables -A FORWARD -i lan0 -j ACCEPT
  n $r iptables -A FORWARD -m conntrack --ctstate ESTABLISHED,RELATED -j ACCEPT
  n $r iptables -t nat -A POSTROUTING -o wan0 -j MASQUERADE
done
case $kind in steady-open*|again-open|both-open) ;; *) n hr iptables -P INPUT DROP;; esac
case $kind in away-open|both-open) ;; *) n mr iptables -P INPUT DROP;; esac
ip -n pc route add default via 192.168.1.1; ip -n tab route add default via 10.7.0.1
# the recorder
for x in pc:36.51.100.2:36.51.100.1 tab:36.51.100.1:36.51.100.2; do
  ns=${x%%:*}
  n "$ns" iptables -N known
  n "$ns" iptables -A known -d 20.0.0.0/8 -p udp --dport 6881 -j RETURN
  other=${x#*:}
  n "$ns" iptables -A known -d "${other%:*}" -p udp -j RETURN
  n "$ns" iptables -A known -d "${other#*:}" -p udp -j RETURN # its own outside address: the library asks itself whether strangers get in
  n "$ns" iptables -A known -p icmp --icmp-type 3 -j RETURN # the system's own "nobody listens here"
  n "$ns" iptables -A known -j DROP
  n "$ns" iptables -A OUTPUT ! -o lo -j known
  n "$ns" ip6tables -A OUTPUT ! -o lo -p udp -j DROP # the system's own neighbour search is no program's
done
strays() { { n $1 iptables -nvxL known; n $1 ip6tables -nvxL OUTPUT; } | awk '$3 == "DROP" { s += $1 } END { print s + 0 }'; }
sent() { n $1 iptables -nvxL OUTPUT | awk '$3 == "known" { print $1, $2 }'; }
be board board > "$log/board" 2>&1 < /dev/null &
for _ in $(seq 100); do [ -s /run/far/board ] && break; sleep 0.1; done
be tab pair > "$log/pair" 2>&1
wait=0 calls=1
case $kind in steady-open-late) wait=9;; again*) calls=3;; esac
if [ "$kind" = off ]; then
  be pc off > "$log/home" 2>&1
  grep -q 'OFF ran' "$log/home" && [ "$(sent pc)" = "0 0" ] && [ "$(sent tab)" = "0 0" ] && r=ok || r=FAIL
  echo "$r $row: sent by the computer at home: $(sent pc) (packets, bytes)"
  exit
fi
be pc home > "$log/home" 2>&1 < /dev/null &
if [ "${row##*.}" != "$row" ] && [ $((${row##*.} % 2)) = 0 ]; then sleep 12; else sleep 2; fi # called at once, and later
[ "$kind" != stray ] || be pc stray > /dev/null 2>&1
be tab device FAR_WAIT=$wait FAR_CALLS=$calls > "$log/device" 2>&1 || true
for r in hr mr; do n $r grep 36.51.100 /proc/net/nf_conntrack > "$log/ports-$r" 2> /dev/null || true; done
got=$(grep -c 'LINE after .* 25 of 25 back' "$log/device" || true); s="$(strays pc) $(strays tab)"
want="0 0"; [ "$kind" != stray ] || want="1 0"
[ "$got" = "$calls" ] && [ "$s" = "$want" ] && r=ok || r=FAIL
echo "$r $row: strays $s; device sent $(sent tab) (packets, bytes); $(grep '^CALL' "$log/device" | sed 's/, clock.*//' | tr '\n' ';')"
