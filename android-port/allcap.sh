# sh allcap.sh: every track as played (60 a second at most), the graphics chip's warmth with it; the outcome in build/allcap.txt
cd "$(dirname "$0")"; sh phone.sh on < /dev/null > /dev/null 2>&1; : > build/allcap.txt
for t in $(grep "^gp,[0-4]," build/events.txt | cut -d, -f2,3); do CAP=60 SECS=${SECS:-46} sh app_tracks.sh $t >> build/allcap.txt; done; sh phone.sh off < /dev/null > /dev/null 2>&1
