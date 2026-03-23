#! /bin/bash

# This script refactors this plugin into a new plugin with a name of your choice.
# To rename the plugin to "catsarebest", run `bash make-new-plugin.sh catsarebest`.

newname="$1"
Newname="$(echo "${newname^}")"
NEWNAME="$(echo "${newname^^}")"

grep -rl meteo_rewind . | grep -v .git | while read name; do
  sed -e "s+meteo_rewind+$newname+g" -i "$name";
done

grep -rl Meteo_rewind . | grep -v .git | while read name; do  
  sed -e "s+Meteo_rewind+$Newname+g" -i "$name";
done 

grep -rl METEO_REWIND . | grep -v .git | while read name; do  
  sed -e "s+METEO_REWIND+$NEWNAME+g" -i "$name";
done 

find . -name "*meteo_rewind*" | grep -v .git | while read name; do
  mv "$name" "$(echo "$name" | sed -e "s+meteo_rewind+$newname+g")"
done

find . -name "*Meteo_rewind*" | grep -v .git | while read name; do
  mv "$name" "$(echo "$name" | sed -e "s+Meteo_rewind+$Newname+g")"
done
