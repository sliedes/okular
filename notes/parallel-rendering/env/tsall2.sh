cd /s; U=/s/ptest/unittestcases; D=/s/src/okular/autotests/data; vs="$1"; shift; modes="$*"
{ for v in $vs; do for m in $modes; do
for f in /s/pdf/mixed.pdf /s/pdf/lin-mixed.pdf /s/pdf/linos-mixed.pdf /s/pdf/lin-simple-multipage.pdf /s/pdf/lin-pdf_with_internal_links.pdf $U/doublepage.pdf $U/orientation.pdf $D/simple-multipage.pdf $D/pdf_with_internal_links.pdf $D/pdf_with_links.pdf; do
echo "$v|$(basename $f .pdf)-$m|qtbench|$f 4 250 10 2 text cold ${m//+/ }"; done; done; done; } | xargs -P 4 -d '\n' -I{} bash -c 'IFS="|" read v t p a <<< "{}"; /s/ts.sh $v $t $p $a > /s/sum/$v.$t.sum'
