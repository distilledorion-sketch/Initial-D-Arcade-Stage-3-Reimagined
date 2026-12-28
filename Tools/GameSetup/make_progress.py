"""make_progress.py OUT TASK=LOG ... : turns the timed lines of a test installation (how-made/stamp.py) into progress.json,
which tells the setup window how long every part takes compared with the others."""
import json,re,sys
from pathlib import Path
# What the player reads for a line of the tools. {0} and {1}: how many of the lines with this text have come, and how many there are.
TEXT=((r'chdman','Copying the disc image'),(r'idas3_game_file_setup','Unpacking the arcade\'s files'),(r'Generated music','Working out the arcade\'s music: song {0} of {1}'),
 (r'Mission (\d+) of (\d+)','Story mode: mission {0} of {1}'),(r'Added the road','Roads: {0} of {1}'),(r'Making the roads','Making the roads'),(r'Making the story','Making the story\'s scenes'),
 (r'Checking the disc image|Opening the disc|percent of the disc','Reading the Special Stage disc: part {0} of {1}'),(r'Reducing disk use','Making the files take less room on your drive'),(r'Checking every file|Checked','Checking every file: part {0} of {1}'),
 (r'Made the reflections','Reflections and car shadows are ready'),(r'rival_dialog','The rivals and what they say'),(r'audio|music|sound','Sounds'),
 (r'physics|tuning|rival|fsca','How the cars drive'),(r'course|lamps|crows|navigation|environment|demo_c','Courses'),(r'car_|cars|number_plate|headlight|lamp_trail|smoke|bkfire|aura|driving_effect|showroom','Cars'),
 (r'.*?\w+ \w+','Menus and pictures'))
tasks={}
for pair in sys.argv[2:]:
    task,log=pair.split('=',1);marks=[];total=0
    for l in Path(log).read_text(encoding='utf-8').splitlines():
        at,line=re.match(r'\s*([\d.]+) ?(.*)',l).groups();at=float(at);line=line.strip()
        if line.startswith('END '):assert line=='END 0',(log,line);total=at;break
        if not line or '\\' in line or re.search(r'\w:/',line):continue  # A folder of the test PC
        text=next((t for r,t in TEXT if re.search(r,line)),'')
        marks.append([re.sub("[0-9]+","#",line),at,text,int(task.startswith('Reading the Arcade Stage 3 disc') and not task.endswith('update') and not re.search('chdman|file_setup',line))])
    assert total,log;tasks[task]=dict(total=total,marks=marks)
Path(sys.argv[1]).write_text(json.dumps(tasks,indent=0)+'\n',encoding='utf-8')
for t,v in tasks.items():print('%6.0f s %3d lines  %s'%(v['total'],len(v['marks']),t))
