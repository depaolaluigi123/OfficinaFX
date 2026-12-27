# from the folder work: sh ../go.sh script.lua seconds
cp "../$1" .; rm -f done_ofx.txt; cp "$1" tmp_ofx; mv tmp_ofx cmd_ofx.lua
i=0; while [ $i -lt $(($2*2)) ] && [ ! -f done_ofx.txt ]; do sleep .5; i=$((i+1)); done
cat done_ofx.txt 2>/dev/null || echo PENDING
