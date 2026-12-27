"""Temporary PipeWire settings and E2x2 Pro Audio stereo pairs."""
import argparse, json, subprocess as sp, time, sys, signal, re, os, select, fcntl

ANALOG_MODES=("stereo","mono1","mono2")
ANALOG_CAPTURE="e2mix.analog.capture"
ANALOG_SOURCE="e2mix.rec0"

def props(obj):
    return obj.get("info", {}).get("props", {})

def hardware_device(snapshot):
    devices=[o for o in snapshot if o["type"].endswith(":Device")
             and str(props(o).get("device.vendor.id","")).lower() in ("0x152a","5418")
             and str(props(o).get("device.product.id","")).lower() in ("0x8752","34642")]
    if len(devices)!=1:
        raise ValueError("Expected one 152a:8752 device in pw-dump")
    return devices[0]

def hardware_node(snapshot, role):
    device=hardware_device(snapshot)
    nodes=[o for o in snapshot if o["type"].endswith(":Node")
           and str(props(o).get("device.id"))==str(device["id"])
           and props(o).get("media.class")==role]
    if len(nodes)!=1 or int(props(nodes[0]).get("audio.channels",0))!=6:
        raise ValueError("Select Pro Audio. Expected one six-channel "+role)
    positions=props(nodes[0]).get("audio.position",[])
    if isinstance(positions,str):
        positions=positions.strip("[] ").replace(","," ").split()
    if positions!=["AUX"+str(i) for i in range(6)]:
        raise ValueError("Unexpected channel map: "+str(positions))
    return nodes[0],positions

def analog_command():
    # Keep both ports and the externally visible source name stable for every mode.
    # No automatic links: only the selected E2x2 hardware ports can feed this stream.
    capture={"node.name":ANALOG_CAPTURE,"audio.channels":2,"audio.position":["FL","FR"],
             "node.autoconnect":False,"node.dont-fallback":True,"stream.dont-remix":True,
             "node.passive":True,"adapter.auto-port-config":{"mode":"dsp","position":"preserve"}}
    output={"node.name":ANALOG_SOURCE,"node.description":"E2x2 Analog 1/2",
            "media.class":"Audio/Source","audio.channels":2,"audio.position":["FL","FR"],
            "node.autoconnect":False,"priority.session":1}
    return ["pw-loopback","-n",ANALOG_SOURCE+".bridge","-i",json.dumps(capture),"-o",json.dumps(output)]

def pairs(snapshot, analog_mode="stereo", include_analog=True, analog_only=False):
    if analog_mode not in ANALOG_MODES:raise ValueError("Invalid analog input mode")
    commands=[]
    for playback, role in [(True, "Audio/Sink"), (False,"Audio/Source")]:
        if analog_only and playback:continue
        node,positions=hardware_node(snapshot,role)
        for i in range(3):
            is_analog=not playback and i==0
            if (analog_only and not is_analog) or (is_analog and not include_analog):continue
            if is_analog:
                commands.append(analog_command())
                continue
            title=(["Playback 1/2","Playback 3/4","Playback 5/6"] if playback else
                   ["Analog 1/2","Loopback 1/2","Loopback 3/4"])[i]
            name="e2mix."+("play" if playback else "rec")+str(i)
            external={"node.name":name,"node.description":"E2x2 "+title,
                      "media.class":role,"audio.position":["FL","FR"],"priority.session":1}
            internal={"target.object":props(node)["node.name"],"audio.position":positions[i*2:i*2+2],
                      "stream.dont-remix":True,"node.dont-fallback":True,"node.passive":True}
            a,b=(external,internal) if playback else (internal,external)
            commands.append(["pw-loopback","-n",name+".bridge","-i",json.dumps(a),"-o",json.dumps(b)])
    return commands

def graph():
    return json.loads(sp.check_output(["pw-dump"],timeout=4))

def pro_audio_ready(snapshot):
    return tuple(hardware_node(snapshot, role)[0]["id"]
                 for role in ("Audio/Sink", "Audio/Source"))


def require_pro_audio():
    """Select only the identified E2x2 card; wait for its replacement nodes."""
    # The GUI starts two helpers concurrently. Serialize profile selection so the
    # second helper cannot reset the graph while the first is creating bridges.
    runtime=os.environ.get("XDG_RUNTIME_DIR") or f"/run/user/{os.getuid()}"
    fd=os.open(os.path.join(runtime,"e2mix-profile.lock"),
               os.O_CREAT|os.O_RDWR|os.O_NOFOLLOW,0o600)
    try:
        lock_deadline=time.monotonic()+15
        while True:
            try:
                fcntl.flock(fd,fcntl.LOCK_EX|fcntl.LOCK_NB)
                break
            except BlockingIOError:
                if time.monotonic()>=lock_deadline:
                    raise RuntimeError("Timed out waiting for E2x2 profile selection")
                time.sleep(.1)
        snapshot=graph()
        device=hardware_device(snapshot)
        try:
            pro_audio_ready(snapshot)
            return snapshot
        except ValueError:
            pass
        card_name=props(device).get("device.name")
        if not card_name:
            raise ValueError("E2x2 PipeWire card name unavailable")
        cards=json.loads(sp.check_output(["pactl","-f","json","list","cards"],timeout=4))
        matches=[card for card in cards if card.get("name")==card_name]
        if len(matches)!=1:
            raise ValueError("E2x2 not available through PipeWire PulseAudio")
        active=matches[0].get("active_profile")
        if isinstance(active,dict):active=active.get("name")
        if active!="pro-audio":
            profiles=matches[0].get("profiles",{})
            names=profiles.keys() if isinstance(profiles,dict) else [p.get("name") for p in profiles]
            if "pro-audio" not in names:
                raise ValueError("E2x2 Pro Audio profile is not available")
            result=sp.run(["pactl","set-card-profile",card_name,"pro-audio"],
                          capture_output=True,text=True,timeout=4)
            if result.returncode:
                raise RuntimeError("Cannot select E2x2 Pro Audio: "+result.stderr.strip())
        deadline=time.monotonic()+8
        while True:
            snapshot=graph()
            try:
                pro_audio_ready(snapshot)
                return snapshot
            except ValueError as exc:
                if time.monotonic()>=deadline:
                    raise RuntimeError("E2x2 Pro Audio did not expose six AUX channels: "+str(exc)) from exc
                time.sleep(.1)
    finally:
        os.close(fd)


def external_nodes(commands):
    expected={}
    for cmd in commands:
        for index in (4,6):
            config=json.loads(cmd[index])
            if config.get("media.class") in ("Audio/Sink","Audio/Source"):
                expected[config["node.name"]]=config["media.class"]
    return expected


def bridges_ready(snapshot, expected):
    for name,role in expected.items():
        nodes=[o for o in snapshot if o["type"].endswith(":Node")
               and props(o).get("node.name")==name and props(o).get("media.class")==role]
        if len(nodes)!=1:
            raise ValueError("Waiting for unique virtual device "+name)
        direction="in" if role=="Audio/Sink" else "out"
        channels={props(o).get("audio.channel") for o in snapshot if o["type"].endswith(":Port")
                  and str(props(o).get("node.id"))==str(nodes[0]["id"])
                  and props(o).get("port.direction")==direction}
        # Some adapters publish ports lazily when the first client connects.
        if channels and not {"FL","FR"}.issubset(channels):
            raise ValueError("Waiting for stereo ports on "+name)


def analog_graph(snapshot, mode):
    if mode not in ANALOG_MODES:raise ValueError("Invalid analog input mode")
    hardware,_=hardware_node(snapshot,"Audio/Source")
    nodes=[o for o in snapshot if o["type"].endswith(":Node")]
    def one(name):
        matches=[o for o in nodes if props(o).get("node.name")==name]
        if len(matches)!=1:raise ValueError("Waiting for unique "+name)
        return matches[0]
    capture=one(ANALOG_CAPTURE)
    source=one(ANALOG_SOURCE)
    if props(source).get("media.class")!="Audio/Source":raise ValueError("Incorrect Analog source")
    def port(node,channel,direction):
        matches=[o["id"] for o in snapshot if o["type"].endswith(":Port")
                 and str(props(o).get("node.id"))==str(node["id"])
                 and props(o).get("audio.channel")==channel
                 and props(o).get("port.direction")==direction]
        if len(matches)!=1:raise ValueError("Waiting for port "+channel)
        return int(matches[0])
    in1,in2=(port(hardware,c,"out") for c in ("AUX0","AUX1"))
    left,right=(port(capture,c,"in") for c in ("FL","FR"))
    wanted={"stereo":{(in1,left),(in2,right)},
            "mono1":{(in1,left),(in1,right)},
            "mono2":{(in2,left),(in2,right)}}[mode]
    current={}
    for o in snapshot:
        if not o["type"].endswith(":Link"):continue
        info=o.get("info",{})
        dst=info.get("input-port-id",props(o).get("link.input.port"))
        src=info.get("output-port-id",props(o).get("link.output.port"))
        if dst is None or src is None:continue
        if int(dst) in (left,right):
            current.setdefault((int(src),int(dst)),[]).append(int(o["id"]))
    # The source ID and capture port IDs are checked after every change.
    return (int(source["id"]),int(capture["id"]),left,right),current,wanted

def link_delta(current,wanted):
    # Only alter links terminating at our own capture stream. Leave the other links,
    # including OBS's links to e2mix.rec0, untouched.
    remove=[]
    for pair,ids in current.items():
        remove.extend(ids[1:] if pair in wanted else ids)
    add=sorted(wanted-set(current))
    return sorted(remove),add

def change_analog(mode, identity):
    actual,current,wanted=analog_graph(graph(),mode)
    if actual!=identity:raise ValueError("Analog source changed unexpectedly")
    # Change one output side at a time to minimize the gap and avoid summing
    # both physical inputs while a link is being replaced.
    for dst in sorted(pair[1] for pair in wanted):
        remove,add=link_delta({pair:ids for pair,ids in current.items() if pair[1]==dst},
                              {pair for pair in wanted if pair[1]==dst})
        for link in remove:
            sp.run(["pw-link","-d",str(link)],check=True,timeout=3)
        for src,target in add:
            sp.run(["pw-link","-L","-P",str(src),str(target)],check=True,timeout=3)
    for _ in range(12):
        actual,links,_=analog_graph(graph(),mode)
        if actual!=identity:raise ValueError("Analog source changed unexpectedly")
        if set(links)==wanted and all(len(ids)==1 for ids in links.values()):return
        time.sleep(.05)
    raise RuntimeError("Analog links not confirmed")

def run_bridges(commands, analog_mode=None, managed=False):
    parent=os.getppid()
    active=[]
    stopping=False
    def stop(*unused):
        nonlocal stopping
        stopping=True
        # Release audio nodes even if a graph query is currently blocking.
        for child in active:
            try:
                if child.poll() is None:child.terminate()
            except OSError:pass
    signal.signal(signal.SIGTERM,stop)
    def report(mode,ok,error="",verified=True):
        print(json.dumps({"analog_mode":mode,"ok":ok,"error":error,"verified":verified}),flush=True)
    try:
        expected=external_nodes(commands)
        reserved=set(expected)
        if analog_mode is not None:reserved.add(ANALOG_CAPTURE)
        snapshot=graph()
        original_hardware=pro_audio_ready(snapshot)
        for node in snapshot:
            if node["type"].endswith(":Node") and props(node).get("node.name") in reserved:
                raise ValueError("Another E2Mix bridge already exists: "+props(node)["node.name"])
        for cmd in commands:active.append(sp.Popen(cmd))
        deadline=time.monotonic()+8
        while not stopping:
            if managed and os.getppid()!=parent:return
            if any(p.poll() is not None for p in active):raise RuntimeError("pw-loopback stopped")
            try:bridges_ready(graph(),expected);break
            except ValueError:
                if time.monotonic()>=deadline:raise
                time.sleep(.1)
        if stopping:return
        if analog_mode is not None:
            deadline=time.monotonic()+8
            while not stopping:
                if managed and os.getppid()!=parent:return
                if any(p.poll() is not None for p in active):raise RuntimeError("pw-loopback stopped")
                try:identity,_,_=analog_graph(graph(),analog_mode);break
                except ValueError:
                    if time.monotonic()>=deadline:raise
                    time.sleep(.1)
            if stopping:return
            change_analog(analog_mode,identity);report(analog_mode,True)
            mode=analog_mode
            pending=b""
        print("Audio bridges active. Ctrl+C to stop.",flush=True)
        next_check=time.monotonic()+5
        while not stopping:
            if managed and os.getppid()!=parent:return
            if any(p.poll() is not None for p in active):raise RuntimeError("pw-loopback stopped")
            if time.monotonic()>=next_check:
                snapshot=graph()
                if pro_audio_ready(snapshot)!=original_hardware:
                    raise RuntimeError("E2x2 hardware nodes changed; restart audio bridges")
                bridges_ready(snapshot,expected)
                next_check=time.monotonic()+5
            if analog_mode is None:
                time.sleep(.2)
                continue
            ready,_,_=select.select([sys.stdin],[],[],.2)
            if not ready:continue
            data=os.read(sys.stdin.fileno(),4096)
            if not data:
                if managed:return
                # The controlling process closed its stdin; keep CLI sessions alive.
                analog_mode=None;continue
            pending+=data
            while b"\n" in pending:
                raw,pending=pending.split(b"\n",1)
                requested=raw.decode("ascii",errors="replace").strip()
                if requested not in ANALOG_MODES:
                    report(mode,False,"Invalid analog mode");continue
                try:
                    change_analog(requested,identity)
                    mode=requested;report(mode,True)
                except (ValueError,OSError,RuntimeError,sp.CalledProcessError,sp.TimeoutExpired) as e:
                    # Restore the previous route, without ever replacing the source.
                    try:change_analog(mode,identity)
                    except (ValueError,OSError,RuntimeError,sp.CalledProcessError,sp.TimeoutExpired):
                        report(mode,False,"Analog routing failed; could not restore previous links",False);continue
                    report(mode,False,str(e))
    except KeyboardInterrupt:pass
    finally:
        for p in active:
            if p.poll() is None:p.terminate()
        for p in active:
            try:p.wait(timeout=.25)
            except sp.TimeoutExpired:p.kill();p.wait()

def parse_clock(text):
    keys = {"clock.rate", "clock.quantum", "clock.force-rate", "clock.force-quantum"}
    result = {}
    for key, value in re.findall(r"id:\s*0\s+key:'([^']+)'\s+value:'([0-9]+)'", text):
        if key in keys:
            result[key] = int(value)
    if not keys.issubset(result):
        raise ValueError("PipeWire clock metadata unavailable")
    return {"rate": result["clock.force-rate"] or result["clock.rate"],
            "buffer": result["clock.force-quantum"] or result["clock.quantum"],
            "forcedRate": result["clock.force-rate"], "forcedBuffer": result["clock.force-quantum"]}


def clock_status():
    return parse_clock(sp.check_output(["pw-metadata", "-n", "settings"], text=True, timeout=4))


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("action",choices=["inspect","pairs","analog","clock","reset","clock-status"])
    parser.add_argument("--rate",type=int,choices=[0,44100,48000,88200,96000,176400,192000])
    parser.add_argument("--buffer",type=int,choices=[0,32,64,128,256,512,1024,2048])
    parser.add_argument("--analog-mode",choices=["stereo","mono1","mono2"],default="stereo")
    parser.add_argument("--no-analog",action="store_true")
    parser.add_argument("--managed",action="store_true",help="Stop when the GUI parent exits")
    args=parser.parse_args()
    if args.action == "clock-status":
        print(json.dumps(clock_status()))
        return
    if args.action in ("clock","reset"):
        if args.action=="clock" and args.rate is None and args.buffer is None:
            parser.error("Choose --rate or --buffer")
        for key,value in [("rate",args.rate),("quantum",args.buffer)]:
            if args.action=="reset":value=0
            if value is not None:
                sp.run(["pw-metadata","-n","settings","0","clock.force-"+key,str(value)],check=True,stdout=sp.DEVNULL,timeout=4)
        actual = clock_status()
        for key, expected in (("forcedRate", 0 if args.action == "reset" else args.rate),
                              ("forcedBuffer", 0 if args.action == "reset" else args.buffer)):
            if expected is not None and actual[key] != expected:
                raise ValueError("PipeWire clock change not confirmed")
        print(json.dumps(actual))
        return
    include_analog=not args.no_analog
    snapshot=graph() if args.action=="inspect" else require_pro_audio()
    cmds=pairs(snapshot,args.analog_mode,include_analog,args.action=="analog")
    if args.action=="inspect":
        for cmd in cmds:print(cmd[2],cmd[4],cmd[6])
        return
    run_bridges(cmds,args.analog_mode if include_analog else None,args.managed)
if __name__=="__main__":
    try:main()
    except (ValueError,OSError,RuntimeError,sp.CalledProcessError,sp.TimeoutExpired) as e:sys.exit(str(e))
