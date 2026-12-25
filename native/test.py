from pedalboard import load_plugin
import numpy as np
import sys
p=load_plugin(sys.argv[1])
assert len(p.parameters)==12
for b in p.parameters['bank'].valid_values:
 p.bank=b
 for sr in [44100,48000]:
  events=[(bytes([144,k,100]),.05) for k in (50,53,57)]+[(bytes([128,k,0]),.65) for k in (50,53,57)]
  x=p(events,duration=3,sample_rate=sr)
  print(b,sr,np.max(abs(x)),np.max(abs(x[:,-100:])))
  assert np.isfinite(x).all() and np.max(abs(x))>.005 and np.max(abs(x[:,-100:]))<.001
p.dread=78
state=p.raw_state
p.dread=10
p.raw_state=state
print('Restored',p.dread)
assert abs(p.dread-78)<.1
