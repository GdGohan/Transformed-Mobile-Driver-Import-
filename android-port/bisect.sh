for b in 0 1 2 3 4 5 6 7; do sh pic.sh hb$b SASRT_HALFBIT=$b; done
ffmpeg -v error -y $(for b in 0 1 2 3 4 5 6 7; do echo -i build/hb$b.png; done) -filter_complex "$(for b in 0 1 2 3 4 5 6 7; do echo -n "[$b]crop=360:190:250:420[c$b];"; done)[c0][c1][c2][c3]hstack=4[x];[c4][c5][c6][c7]hstack=4[y];[x][y]vstack" -frames:v 1 build/hb.png < /dev/null
