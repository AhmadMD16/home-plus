#!/usr/bin/env python3
"""Home+ 0.35.0. Standard Python 3, no account password or third-party modules."""
import getpass, hashlib, hmac, http.client, ipaddress, json, os, re, subprocess, time
from pathlib import Path

HOSTS={'eu':'openapi.tuyaeu.com','eu-w':'openapi-weaz.tuyaeu.com'}
def get(cloud,path,token=''):
    stamp=str(int(time.time()*1000))
    msg=cloud['client']+token+stamp+'GET\n'+hashlib.sha256(b'').hexdigest()+'\n\n'+path
    signature=hmac.new(cloud['secret'].encode(),msg.encode(),hashlib.sha256).hexdigest().upper()
    headers={'client_id':cloud['client'],'sign_method':'HMAC-SHA256','t':stamp,'sign':signature}
    if token: headers['access_token']=token
    client=http.client.HTTPSConnection(HOSTS[cloud['region']],timeout=12)
    try:
        client.request('GET',path,headers=headers)
        res=client.getresponse()
        data=json.loads(res.read(4000000))
        if not data.get('success'):
            raise RuntimeError('Tuya-kod '+str(data.get('code'))+'. Kontrollera datacenter, behörigheter och nycklar.')
        return data['result']
    finally: client.close()

def choose(question,maximum):
    while True:
        s=input(question+' ').strip()
        if s.isdigit() and 0<=int(s)<=maximum:return int(s)
        print('Välj 0 till',maximum)

def device(cloud,token,device_id,name):
    if not re.fullmatch('[a-zA-Z0-9_-]{1,96}',device_id): raise ValueError('Ogiltigt enhets-ID')
    status=get(cloud,'/v1.0/iot-03/devices/'+device_id+'/status',token)
    codes={p['code']:p['value'] for p in status}
    switches=[k for k,v in codes.items() if isinstance(v,bool) and re.fullmatch('switch(_led|_[0-9]+)?',k)]
    if not switches:
        print('Ingen kompatibel strömbrytare hittades.');return
    for i,k in enumerate(switches,1):print(i,k)
    i=choose('Välj strömbrytare, 0 hoppar över',len(switches))
    if not i:return
    t=choose('1 lampa, 2 uttag, 3 fläkt, 0 hoppar över',3)
    if not t:return
    label=input('Visningsnamn ['+name+'] ').strip() or name
    return dict(id=device_id,name=label[:36],type=['','light','switch','fan'][t],power=switches[i-1],
                dim=t==1 and 'bright_value_v2' in codes,rgb=t==1 and 'colour_data_v2' in codes and 'work_mode' in codes)

def main():
    print('Home+ 0.35.0 · Smart Life\nLäser enheter från Tuya. Inga enheter slås på eller av.')
    region=input('Datacenter, eu för Central Europe eller eu-w för Western Europe [eu] ').strip() or 'eu'
    if region not in HOSTS:raise ValueError('Välj eu eller eu-w')
    cloud=dict(region=region,client=input('Tuya Access ID ').strip(),secret=getpass.getpass('Tuya Access Secret (dold) ').strip(),rooms=[])
    if not all(re.fullmatch('[a-zA-Z0-9_-]{1,96}',cloud[k]) for k in ('client','secret')):raise ValueError('Kontrollera nycklarna.')
    token=get(cloud,'/v1.0/token?grant_type=1')['access_token']
    try: devices=get(cloud,'/v1.0/iot-01/associated-users/devices?size=50',token).get('devices',[])
    except RuntimeError:devices=[]
    print('Lägg den lampa du vill dimra eller färgsätta först i varje rum.')
    while len(cloud['rooms'])<20:
        room=input('Rumsnamn (tomt avslutar) ').strip()
        if not room:break
        items=[]
        while len(items)<5:
            for i,d in enumerate(devices,1):print(i,d.get('name','Enhet'))
            s=input('Enhetsnummer eller Device ID från Tuya (tomt avslutar rummet) ').strip()
            if not s:break
            d=devices[int(s)-1] if s.isdigit() and 1<=int(s)<=len(devices) else {'id':s,'name':'Enhet'}
            try:item=device(cloud,token,d['id'],d.get('name') or 'Enhet')
            except (RuntimeError, ValueError) as err:print(err);continue
            if item:items.append(item)
        if items:cloud['rooms'].append(dict(name=room[:36],devices=items))
    if not cloud['rooms']:print('Inga ändringar.');return
    payload=json.dumps(cloud,ensure_ascii=False).encode()
    host=input('TV:ns lokala IPv4 för överföring med SSH, eller Enter för att spara lokalt ').strip()
    if host:
        addr=ipaddress.IPv4Address(host)
        if not addr.is_private or addr.is_loopback or addr.is_link_local or addr.is_unspecified:raise ValueError('Använd TV:ns lokala adress.')
        port=int(input('Befintlig SSH-port [22] ') or 22)
        if not 1<=port<=65535:raise ValueError('Ogiltig port')
        if input('Skriv JA för att installera eller ersätta smart-life.json på '+host+' ')!='JA':return
        command="""set -eu
cd /var/lib/homeplus
umask 077
f=$(mktemp ./smart-life.XXXXXX)
trap 'rm -f "$f"' EXIT
cat > "$f"
test "$(wc -c < "$f")" -eq SIZE
chmod 600 "$f"
mv -f "$f" smart-life.json
""".replace('SIZE',str(len(payload)))
        subprocess.run(['ssh','-T','-p',str(port),'root@'+str(addr),command],input=payload,check=True)
        print('Klart. Stäng och öppna Smarta hem på TV:n.')
    else:
        dest=Path.home()/'smart-life.json'
        with os.fdopen(os.open(dest,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600),'wb') as f:f.write(payload)
        print('Privat fil skapad i',dest,'– dela den inte. Kopiera till /var/lib/homeplus/smart-life.json med filskydd 600.')

if __name__=='__main__':
    try:main()
    except (EOFError,KeyboardInterrupt):print('Avbrutet.')
    except FileExistsError:print('smart-life.json finns redan i hemmappen. Flytta den innan du försöker igen.')
    except (ValueError,RuntimeError) as err:print('Avbrutet.',err)
    except Exception as err:print('Kontrollera anslutningen och behörigheterna.',type(err).__name__)
