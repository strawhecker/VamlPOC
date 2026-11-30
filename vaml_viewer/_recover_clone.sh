#!/bin/bash
SRC="$HOME/VamlPOC"
R="/mnt/hgfs/VamlPOC/build/_s1582_bk/recovered"
mkdir -p "$R"
for f in \
 src/core/include/vaml/core/DependencyProperty.h \
 src/core/include/vaml/core/FrameworkElement.h \
 src/core/include/vaml/assert/Shouldly.h \
 src/core/include/vaml/mvvm/property_bindable.h \
 src/core/src/FrameworkElement.cpp \
 src/core/src/UIElement.cpp \
 src/core/src/BindingExpression.cpp \
 src/core/src/StyleApplier.cpp \
 src/core/src/EnumDomainRegistry.cpp \
 src/core/src/ObservableObject.cpp \
 src/core/src/VamlReader.cpp \
 src/tools/src/parity/DualPathParity.cpp ; do
  b=$(basename "$f")
  if [ -f "$SRC/$f" ]; then
    cp -f "$SRC/$f" "$R/clone_$b"
    echo "ok $b $(wc -c < "$SRC/$f")"
  else
    echo "MISS $f"
  fi
done
