"""missing_parts.py: writes missing_parts.json, the shop attachments that the game data lists without slot and models: number -> [slot, models].
Matched by their name and features in the shop against the same attachment on other guns, and by the unique guns' cards; data.py of both families fills them in."""
import json,os
H=os.path.dirname(os.path.abspath(__file__)); O={}
def add(slot,**k):
    for m,p in k.items(): O['0x'+m[1:]]=[slot,['w_'+x for x in p.split()]]
A1,A2,V1,V2='at_angledgrip_01','at_angledgrip_02','at_vertgrip_01','at_vertgrip_02'; R1='at_rail_bottom_01 '+A1; T1,T2='at_flashlight_torch_01','at_flashlight_torch_02'; P1,P2='at_pi_flashlight_01','at_pi_flashlight_02'
# foregrips: Treadbound Tactical, Treadbound Compact, Aftermath Tactical, Alpha Defense Compact
def grips(a,b,c,d,first=A1,slot='underslung'): add(slot,**{'_'+a:first,'_'+b:A2,'_'+c:V1,'_'+d:V2})
def torches(a,b,slot='accessory'): add(slot,**{'_'+a:T1,'_'+b:T2})   # Brighthour Tactical, Aftermath Tactical
grips('B94FA45A','6FB59127','7AB68482','88822019',R1)                 # FRA
grips('9308FFA4','1C371202','53F74B88','82A128DB')                    # Duke 556
grips('95E830F0','B40E6D3C','64F77195','3A331C01')                    # LMG 6
grips('CCB5C7C8','DC62E722','441BE010','C386DEEC',R1)                 # KVGA-12
grips('7CD2468C','AE90AA08','20595BA2','3216FF1D')                    # Moreland, Gorse
grips('F3A382F8','6A8AF0CD','DEC7852C','16C7752B')                    # VF5, VF5C
add('underslung',_DDF4344B=A2,_04069870=V1,_1AC7C5F2=V2)              # Vatra
grips('B4812AE8','A6728ECB','9FD9A601','AF6C4526')                    # Mediator
grips('1735499B','DE06D73F','224ADFE6','D00FBB71',R1)                 # M306
add('underslung',_C81450E7='smg_zhangwu_01_fgrip_01')                 # Type 9
torches('77D431B1','8D265C55'); torches('91DFFC24','201D98A1'); torches('8A62B7E3','64E96CF1'); torches('257183AC','4324BF12'); torches('403651DC','309CB2A9'); torches('3CD7654B','D8219BCD')   # 556, KVGA-12, PD-90, Vatra, Mediator, M306
add('accessory',_7FDAFDBC=P1,_8D899919=P2,_549A5DD8=P1,_04F63E8D=P2)  # K17, Mediator: Brighthour Compact, Convert Compact
add('muzzle',_F70AEB6B='at_suppressor_01',_DCC9B6E9='at_suppressor_02')   # 556
# iron sights
add('sight_rear',_D102823E='at_ironsights_01a',_E33D26B3='ar_duke_01_handle_02')   # 556: folding, aftermarket (on the card of the Clunker)
add('Sight',_02B6274C='ar_adb_01_sight_r_01')                         # FRA; the icon shows the aftermarket one
add('sight_front',_6FC18602='ar_kozlov_01_rearsight_02 ar_kozlov_01_sight_f_02')
# PD-90
add('sight_front',_099C11C0='smg_adb_01_rail_01'); add('carry_handle',_C3AFC9E7='smg_adb_01_ironsights_f_01')   # without the handle the plain front sight comes into view
add('optic',_5AD9592B='at_pi_optic_dot_01',_6C65FC44='at_pi_optic_dot_02',_F3024398='at_pi_optic_holo_01',_2744AC1C='at_pi_optic_holo_02',_7245024F='at_optic_dot_01',_6FAE7D22='at_optic_dot_03',_BD02787A='at_optic_holo_01',_23E84644='at_optic_holo_02')
# stocks: standard wood, standard polymer, with cheek riser in wood and polymer
def stocks(a,b,c,d,st,ri): add('Stock',**{'_'+a:st,'_'+b:st,'_'+c:st+' '+ri,'_'+d:st+' '+ri})
stocks('939011A3','48663C0C','8DAD100A','37F1FD05','sg_masonkeen_01_stock_01','sg_masonkeen_01_cheekriser_01')
stocks('FB6607A7','A5B75C47','9C827970','B2C3A5F2','sg_fortune_01_stock_01','sg_fortune_01_cheekriser_01')
stocks('3968C3FA','958608F1','29CE70C1','D9C532A7','sr_fortune_01_stock_01','sg_fortune_01_cheekriser_01')   # the Laird has no riser of its own
stocks('01743993','F3419D2E','12B69766','BFAF7CC4','sr_shrewsbury_01_stock_01','sr_shrewsbury_01_cheekriser_01')   # on the card of the FIB SM-69
add('Stock',_DEEA4961='smg_vomfeuer_01_nostock')
# pistol grips
add('pgrip',_A657BDAF='sg_fortune_01_pgrip_01',_8AA88651='sg_fortune_01_pgrip_02',_C16D5888='ar_duke_01_pgrip_01',_E3951CCB='ar_duke_01_pgrip_02',_B3EB9A47='ar_duke_01_pgrip_01',_34D51C0C='ar_duke_01_pgrip_02',_EE48726A='pi_girardi_01_pgrip_01',_BC8A0EEE='pi_girardi_01_pgrip_01')
add('hguard',_18CFE777='tr_hillinger_01_handguard_01'); add('MAGAZINE',_6A573DDB='at_ar_mag_01b')
# the same as what the icon shows, nothing to draw: 556 standard sights 87B76FAD, PD-90 standard sights FB877597 (behind the handle), ES9 standard sights 629F205A, long revolver frames E9B2CF80 and 3DB9C836, Drifter and Hobo sights 45D2DDA5 and 6CA6EF41 (one model for both)
json.dump(O,open(H+'/missing_parts.json','w'),indent=0,sort_keys=True); print(len(O))
