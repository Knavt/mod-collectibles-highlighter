"""Generate coordinate-only index from a local GTABase marker JSON array."""
import json,sys,math,zlib
groups=[
"card",
"cocaine-flamingo magazine style-magazine comics book-swap luxury-watch playlist clothing-pickups",
"treasure doubloon shipwreck underwater message-bottle",
"easter-egg vice-city-portal meteorite mural ahol-street-art",
"waink-curiosity waink-landmark waink-sculpture waink-noflusher waink-peewee",
"hidden-package yellow-loot-box scoop-container",
"safe bank gang-compound gang-operation payday-loan smash-n-grab towable-atm kitty-litter-lab fence",
"random-event side-mission",
"stunt-jump base-jump under-the-bridge knife-flight parachuting",
"unique-weapon weapon-spawn armor-spawn",
"race race-challenge golf gym pool arcade basketball drone-race fishing mini-golf shooting-range hunting car-meet meditation",
"garage vehicle-mod-shop car-wash pay-n-spray public-transport marina airport ferry vehicle-spawn bus-stop ev-charger standout-vehicle vehicle-rental vehicle-request helipad wyman-car parking-garage car-dealership gas-station",
"safehouse landmark police-station fire-station hospital atm",
"clothing haircut tattoo food-and-drink nightclub ammu-nation bar cafe-takeout convenience-store liquor-store electronics clothing-souvenir clothing-sportswear clothing-formal clothing-thrift footwear street-food"]
labels="""карточка
фламинго|журнал|журнал мод|комикс|книгообмен|часы|плейлист|одежда
сокровище|дублон|затонувший корабль|подводная находка|послание в бутылке
пасхалка|портал|метеорит|мурал|граффити
скан WAiNK|достопримечательность WAiNK|скульптура WAiNK|скан WAiNK|скан WAiNK
тайник|жёлтый ящик|контейнер Scoop
сейф|банк|база банды|операция банды|займы|витрина|банкомат для буксировки|лаборатория|скупщик
случайная встреча|побочное задание
трамплин|бейсджамп|пролёт под мостом|пролёт на боку|парашют
уникальное оружие|оружие|броня
гонка|заезд|гольф|спортзал|бильярд|автоматы|баскетбол|гонка дронов|рыбалка|мини-гольф|тир|охота|автовстреча|медитация
гараж|тюнинг|мойка|покраска|транспорт|пристань|аэропорт|паром|машина|остановка|зарядка|редкая машина|прокат|заказ авто|вертолётная площадка|машина Ваймана|паркинг|автосалон|заправка
убежище|достопримечательность|полиция|пожарная часть|больница|банкомат
одежда|парикмахерская|тату|еда|клуб|Ammu-Nation|бар|кафе|магазин|алкомаркет|электроника|сувениры|спортивная одежда|костюмы|секонд-хенд|обувь|уличная еда""".splitlines()
table={}
for j,(g,l) in enumerate(zip(groups,labels,strict=True)):
 for k,t in zip(g.split(),l.split('|'),strict=True): table[k]=(j,t)
import re
types=re.findall(r'"([^"]+)"',open("symbols.inc").read())
rows=[];seen=set()
for a in json.load(open(sys.argv[1],encoding='utf8')):
 x,y=float(a['x']),float(a['y'])
 if not(abs(x)<15000 and abs(y)<15000): raise ValueError(a['id'])
 c=a['category'];j,t=table['card' if c.startswith('card-') else c]
 key=zlib.crc32(a['id'].encode())
 if not key or key in seen: raise ValueError('duplicate ID')
 seen.add(key)
 rows.append('{%.3ff,%.3ff,%du,%d,"%s",%d},'%(x,y,key,j,t,types.index(c)))
open("points.inc","w",encoding="utf8").write("\n".join(rows)+"\n")
