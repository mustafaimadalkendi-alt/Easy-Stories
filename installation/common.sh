: "${REPO:=Umfeld/umfeld}"        # owner/repo on Codeberg
: "${UMFELD_REF:=main}"           # branch | tag | commit (see REF_KIND)
: "${REF_KIND:=branch}"           # one of: branch | tag | commit
: "${BASE_HOST:=https://codeberg.org}"

BASE_URL="${BASE_URL:-$BASE_HOST/$REPO/raw/$REF_KIND/$UMFELD_REF/installation}"
BUNDLE_URL="${BUNDLE_URL:-$BASE_URL/Brewfile}"