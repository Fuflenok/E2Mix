import contextlib
import io
import json
import unittest
from unittest.mock import patch
import mint

SAMPLE = """Found \"settings\" metadata 34
update: id:0 key:'clock.rate' value:'48000' type:''
update: id:0 key:'clock.quantum' value:'1024' type:''
update: id:0 key:'clock.force-rate' value:'0' type:''
update: id:0 key:'clock.force-quantum' value:'128' type:''
"""

class ClockTests(unittest.TestCase):
    def test_metadata(self):
        self.assertEqual(mint.parse_clock(SAMPLE), dict(rate=48000, buffer=128, forcedRate=0, forcedBuffer=128))
        self.assertEqual(mint.parse_clock(SAMPLE.replace("value:'0'", "value:'44100'"))["rate"], 44100)
        with self.assertRaises(ValueError):
            mint.parse_clock("")

    def test_read_only(self):
        with patch('sys.argv', ['mint.py', 'clock-status']), patch('mint.sp.run') as write, patch('mint.sp.check_output', return_value=SAMPLE), contextlib.redirect_stdout(io.StringIO()) as out:
            mint.main()
            write.assert_not_called()
            self.assertEqual(json.loads(out.getvalue())['buffer'], 128)

    def test_automatic(self):
        auto = SAMPLE.replace("value:'128'", "value:'0'")
        with patch('sys.argv', ['mint.py','clock','--buffer','0']), patch('mint.sp.run') as write, patch('mint.sp.check_output', return_value=auto), contextlib.redirect_stdout(io.StringIO()) as out:
            mint.main()
            self.assertEqual(write.call_args.args[0], ['pw-metadata','-n','settings','0','clock.force-quantum','0'])
            self.assertEqual(json.loads(out.getvalue())['forcedBuffer'], 0)

    def test_rejected_change(self):
        with patch('sys.argv', ['mint.py','clock','--buffer','64']), patch('mint.sp.run'), patch('mint.sp.check_output', return_value=SAMPLE):
            with self.assertRaisesRegex(ValueError, 'not confirmed'):
                mint.main()

class AnalogModeTests(unittest.TestCase):
    def setUp(self):
        self.snapshot=[
            {"type":"PipeWire:Interface:Device","id":10,"info":{"props":{
                "device.vendor.id":"0x152a","device.product.id":"0x8752"}}},
        ]
        for nid,role,name in ((20,"Audio/Sink","sink"),(21,"Audio/Source","source")):
            self.snapshot.append({"type":"PipeWire:Interface:Node","id":nid,"info":{"props":{
                "device.id":10,"media.class":role,"node.name":name,"audio.channels":6,
                "audio.position":["AUX"+str(i) for i in range(6)]}}})
        for nid,name,role in ((30,mint.ANALOG_CAPTURE,"Stream/Input/Audio"),(31,mint.ANALOG_SOURCE,"Audio/Source")):
            self.snapshot.append({"type":"PipeWire:Interface:Node","id":nid,"info":{"props":{"node.name":name,"media.class":role}}})
        for pid,nid,channel,direction in ((101,21,"AUX0","out"),(102,21,"AUX1","out"),(103,21,"AUX2","out"),(201,30,"FL","in"),(202,30,"FR","in"),(301,31,"FL","out")):
            self.snapshot.append({"type":"PipeWire:Interface:Port","id":pid,"info":{"props":{"node.id":nid,"audio.channel":channel,"port.direction":direction}}})
    def add_link(self,snapshot,link_id,src,dst):
        snapshot.append({"type":"PipeWire:Interface:Link","id":link_id,"info":{"output-port-id":src,"input-port-id":dst}})
    def test_existing_pairs_are_unchanged(self):
        all_pairs=mint.pairs(self.snapshot)
        remaining=mint.pairs(self.snapshot,include_analog=False)
        self.assertEqual(len(all_pairs),6)
        self.assertEqual(len(remaining),5)
        for mode in mint.ANALOG_MODES:
            self.assertEqual(mint.pairs(self.snapshot,mode,include_analog=False),remaining)
            analog=mint.pairs(self.snapshot,mode,analog_only=True)
            self.assertEqual(analog,[mint.analog_command()])
    def test_persistent_source_format(self):
        cmd=mint.analog_command()
        capture=json.loads(cmd[4]);output=json.loads(cmd[6])
        self.assertFalse(capture["node.autoconnect"])
        self.assertFalse(output["node.autoconnect"])
        self.assertEqual(capture["node.name"],mint.ANALOG_CAPTURE)
        self.assertEqual(output["node.name"],"e2mix.rec0")
        self.assertEqual(output["media.class"],"Audio/Source")
        for props in (capture,output):
            self.assertEqual(props["audio.position"],["FL","FR"])
            self.assertEqual(props["audio.channels"],2)
    def test_route_modes(self):
        for mode,wanted in (("stereo",{(101,201),(102,202)}),("mono1",{(101,201),(101,202)}),("mono2",{(102,201),(102,202)})):
            identity,current,desired=mint.analog_graph(self.snapshot,mode)
            self.assertEqual(identity,(31,30,201,202))
            self.assertEqual(current,{})
            self.assertEqual(desired,wanted)
    def test_switch_only_one_link_and_keep_obs(self):
        self.add_link(self.snapshot,401,101,201)
        self.add_link(self.snapshot,402,102,202)
        self.add_link(self.snapshot,999,301,900)  # OBS link outside our capture stream
        identity,current,wanted=mint.analog_graph(self.snapshot,"mono1")
        self.assertEqual(mint.link_delta(current,wanted),([402],[(101,202)]))
        after=[o for o in self.snapshot if o["id"]!=402]
        self.add_link(after,403,101,202)
        with patch("mint.graph",side_effect=[self.snapshot,after]),patch("mint.sp.run") as run:
            mint.change_analog("mono1",identity)
            self.assertEqual([x.args[0] for x in run.call_args_list],
                   [["pw-link","-d","402"],["pw-link","-L","-P","101","202"]])
        identity,current,wanted=mint.analog_graph(after,"stereo")
        self.assertEqual(mint.link_delta(current,wanted),([403],[(102,202)]))
    def test_changed_source_is_rejected(self):
        identity,_,_=mint.analog_graph(self.snapshot,"stereo")
        self.snapshot[-1]["id"]=999
        node=next(o for o in self.snapshot if o["id"]==31)
        node["id"]=32
        with patch("mint.graph",return_value=self.snapshot),patch("mint.sp.run") as run:
            with self.assertRaisesRegex(ValueError,"changed"):
                mint.change_analog("mono1",identity)
            run.assert_not_called()
    def test_invalid_mode(self):
        with self.assertRaises(ValueError):
            mint.pairs(self.snapshot,"wrong")

class BackgroundTests(unittest.TestCase):
    def test_managed_bridge_stops_when_parent_exits(self):
        from unittest.mock import Mock
        process=Mock()
        process.poll.return_value=None
        snapshot=AnalogModeTests();snapshot.setUp()
        hardware=[o for o in snapshot.snapshot if o["id"] in (10,20,21)]
        commands=mint.pairs(hardware,analog_only=True)
        with patch("mint.os.getppid", side_effect=[1000,1]),patch("mint.signal.signal"),patch("mint.graph",return_value=hardware),patch("mint.sp.Popen",return_value=process),contextlib.redirect_stdout(io.StringIO()):
            mint.run_bridges(commands,managed=True)
        process.terminate.assert_called_once()
        process.wait.assert_called_once()
    def test_desktop_entries(self):
        import configparser
        from pathlib import Path
        folder=Path(__file__).resolve().parent
        for filename,command in (("e2mix.desktop","E2Mix"),("e2mix-autostart.desktop","E2Mix --background")):
            config=configparser.ConfigParser();config.read(folder/filename,encoding="utf-8")
            self.assertEqual(config["Desktop Entry"]["Exec"],command)
            self.assertEqual(config["Desktop Entry"]["TryExec"],"E2Mix")
            self.assertEqual(config["Desktop Entry"]["Icon"],"e2mix")
            self.assertFalse(config["Desktop Entry"].getboolean("Terminal"))
        self.assertTrue((folder/"e2mix.png").read_bytes().startswith(b"\x89PNG\r\n\x1a\n"))

if __name__ == '__main__':
    unittest.main()
