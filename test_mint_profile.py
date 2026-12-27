import json
import os
import tempfile
import unittest
from unittest.mock import patch, Mock
import mint

CARD='alsa_card.usb-Topping_E2x2-00'
def obj(i,t,**props):return {'id':i,'type':'PipeWire:Interface:'+t,'info':{'props':props}}
def hardware(pro=True):
    n=6 if pro else 3
    positions=[f'AUX{i}' for i in range(n)] if pro else ['FL','FR','LFE']
    return [obj(1,'Device',**{'device.vendor.id':'0x152a','device.product.id':'0x8752','device.name':CARD}),
            *[obj(i,'Node',**{'device.id':1,'media.class':r,'audio.channels':n,'audio.position':positions,'node.name':r}) for i,r in [(2,'Audio/Sink'),(3,'Audio/Source')]]]
def cards(active='output:analog-surround-21',available=True):
    return json.dumps([{'name':'other','active_profile':'off','profiles':{'pro-audio':{}}},
                       {'name':CARD,'active_profile':active,'profiles':{'pro-audio':{}} if available else {}}]).encode()
class TestProfile(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.env=patch.dict(os.environ,{'XDG_RUNTIME_DIR':self.tmp.name});self.env.start();self.addCleanup(self.env.stop)
    def test_already_pro(self):
        with patch.object(mint,'graph',return_value=hardware()),patch.object(mint.sp,'check_output') as pactl:
            self.assertEqual(mint.require_pro_audio(),hardware());pactl.assert_not_called()
    def test_switch_and_wait(self):
        with patch.object(mint,'graph',side_effect=[hardware(False),hardware(False),hardware()]),patch.object(mint.sp,'check_output',return_value=cards()),patch.object(mint.sp,'run',return_value=Mock(returncode=0)) as set_profile,patch.object(mint.time,'sleep'):
            self.assertEqual(mint.require_pro_audio(),hardware());set_profile.assert_called_once_with(['pactl','set-card-profile',CARD,'pro-audio'],capture_output=True,text=True,timeout=4)
    def test_profile_already_selected_but_graph_pending(self):
        with patch.object(mint,'graph',side_effect=[hardware(False),hardware()]),patch.object(mint.sp,'check_output',return_value=cards('pro-audio')),patch.object(mint.sp,'run') as set_profile:
            self.assertEqual(mint.require_pro_audio(),hardware());set_profile.assert_not_called()
    def test_missing_device(self):
        with patch.object(mint,'graph',return_value=[]),patch.object(mint.sp,'run') as set_profile:
            with self.assertRaisesRegex(ValueError,'Expected one'):mint.require_pro_audio()
            set_profile.assert_not_called()
    def test_profile_unavailable(self):
        with patch.object(mint,'graph',return_value=hardware(False)),patch.object(mint.sp,'check_output',return_value=cards(available=False)),patch.object(mint.sp,'run') as set_profile:
            with self.assertRaisesRegex(ValueError,'not available'):mint.require_pro_audio()
            set_profile.assert_not_called()
    def test_switch_failure(self):
        with patch.object(mint,'graph',return_value=hardware(False)),patch.object(mint.sp,'check_output',return_value=cards()),patch.object(mint.sp,'run',return_value=Mock(returncode=1,stderr='denied')):
            with self.assertRaisesRegex(RuntimeError,'denied'):mint.require_pro_audio()
    def test_timeout(self):
        with patch.object(mint,'graph',return_value=hardware(False)),patch.object(mint.sp,'check_output',return_value=cards('pro-audio')),patch.object(mint.time,'monotonic',side_effect=[0,0,9]):
            with self.assertRaisesRegex(RuntimeError,'six AUX'):mint.require_pro_audio()
    def test_all_pairs(self):
        expected=mint.external_nodes(mint.pairs(hardware()))
        self.assertEqual(set(expected),{'e2mix.play0','e2mix.play1','e2mix.play2','e2mix.rec0','e2mix.rec1','e2mix.rec2'})
        nodes=[obj(i,'Node',**{'node.name':n,'media.class':r}) for i,(n,r) in enumerate(expected.items(),100)]
        mint.bridges_ready(nodes,expected)
        with self.assertRaisesRegex(ValueError,'virtual device'):mint.bridges_ready(nodes[:-1],expected)
        with self.assertRaisesRegex(ValueError,'stereo ports'):mint.bridges_ready(nodes+[obj(999,'Port',**{'node.id':100,'port.direction':'in','audio.channel':'FL'})],expected)
    def test_split_helpers(self):
        self.assertEqual(len(mint.external_nodes(mint.pairs(hardware(),include_analog=False))),5)
        self.assertEqual(mint.external_nodes(mint.pairs(hardware(),analog_only=True)),{'e2mix.rec0':'Audio/Source'})
if __name__=='__main__':unittest.main()
