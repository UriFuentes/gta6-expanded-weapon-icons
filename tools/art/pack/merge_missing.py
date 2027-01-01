"""merge_missing.py NEWDIR [write]: adds parts drawn later (NEWDIR/short and NEWDIR/long, made by batch.py) to the catalogs all and all_b.
Only parts that were not there or not drawn before are taken, and those in AGAIN; drawings that were there stay as they are. Without `write` it only tells."""
import json,os,shutil,sys
P=os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\','/')+'/'; NEW=sys.argv[1]; WRITE=sys.argv[2:]==['write']
# the Mediator's modular and light stocks: now with the pistol grip that was left out
AGAIN={('hawk_little_mediator','0x4F6A9BD7'),('hawk_little_mediator','0x7C9FF641')}
# their place is on a part that is not in the icon: drawn only together with that one (pack.py); so are all on the M306's chassis
WITH={('mason_keen_shortstraw','0x77250ECF'),('shrewsbury_hobo','0xA360CDC3'),('hawk_little_mediator','0x34D51C0C'),('hillinger_boomer','0xE3951CCB')}
add=up=0
for fam,root in(('short','all'),('long','all_b')):
    c=json.load(open(P+root+'/catalog.json')); G={g['folder']:g for g in(c['guns'] if isinstance(c['guns'],list) else c['guns'].values())}
    for fo in sorted(os.listdir(f'{NEW}/{fam}')):
        s=f'{NEW}/{fam}/{fo}/'
        if not os.path.exists(s+'gun.json'): continue
        d=f'{P}{root}/guns/{fo}/'; gj=json.load(open(d+'gun.json')); old={e['mod']:e for e in gj['mods']}; out=[]; new=json.load(open(s+'gun.json')); assert new['fit']==gj['fit'] and new['spec']==gj['spec'],fo
        take=set()
        for e in new['mods']:
            o=old.get(e['mod'])
            if o is None or ((e.get('done') or e.get('same_as')) and not o.get('done') and not o.get('same_as') and not o.get('drawn_in_icon')) or (fo,e['mod']) in AGAIN:
                take.add(e['mod']); e['added']='2027-01-01'; out.append(e); add+=o is None; up+=o is not None; print(new['name'],e['mod'],e.get('name'),e['slot'],'new' if o is None else 'again' if o.get('done') else 'was: '+str(o.get('reason') or o.get('same_as')),'->','drawn' if e.get('done') else e.get('same_as') or e.get('reason'))
            else: out.append(o)
        for e in out:
            if (fo,e['mod']) in WITH or fo=='hillinger_m306' and e.get('added') and e.get('needs_one_of'):
                assert e['needs_one_of']; take|={e['mod']} if not e.get('only_with_that') else set(); e['only_with_that']=True; e['replaces']=False
        assert {e['mod'] for e in out}>=set(old),fo; files={e['file'] for e in out if e['mod'] in take and e.get('done')}
        for e in out:
            if e.get('same_as'): assert [x for x in out if x['mod']==e['same_as']][0].get('done') or not e.get('done'),(fo,e['mod'])
        if WRITE and take:
            for f in os.listdir(s):
                b=f[2:] if f[:2] in('h_','w_') else f
                if any(b.startswith(x+'_') or b==x+'.npz' for x in files): shutil.copy2(s+f,d+f)
            gj['mods']=out; G[fo]['mods']=out; json.dump(gj,open(d+'gun.json','w'),indent=1)
    if WRITE: json.dump(c,open(P+root+'/catalog.json','w'),indent=1)
print(add,'new,',up,'drawn that were not')
