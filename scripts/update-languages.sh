#!/bin/bash
# Copyright (C) 2026 iceman50

# Takes translations over that were made elsewhere (.po files in one folder, named after their domain and language, as in
# libdcpp-de.po and dcpp-win32-de.po), and merges them with the texts of the sources.

# Run it in scripts/ with the folder as its argument. It needs the tools of gettext.

cd ..

SOURCE=$1
if [[ ! -d $SOURCE ]] ; then
	echo $SOURCE is not a directory && exit 1
fi

shopt -s nullglob

process() {

PREFIX=$1
DIR=$2

echo Processing $PREFIX...

# move all files to the root dir
find $SOURCE -type f -exec mv '{}' $SOURCE \;

pushd $DIR > /dev/null

for a in $SOURCE/${PREFIX}-*.po ; do
	FILE=${a#$SOURCE/${PREFIX}-}
	echo $FILE

	if [ -f $FILE ] ; then
		msgmerge -U -C $FILE $a $PREFIX.pot
	else
		msgmerge -U $a $PREFIX.pot
	fi && mv $a $FILE
done

popd > /dev/null

}

python scripts/update-translations.py

process libdcpp dcpp/po
process dcpp-win32 ui/po
