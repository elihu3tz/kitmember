#!/usr/bin/env bash
# plumbing/add_member.sh — מצרף member חדש ל-main בלי לשכתב היסטוריה.
#
#   member   = Join(tree(DIR), ∅)                          → refs/heads/member/<name>
#   main'    = Join(tree(main) + members/<name> + JSON, (main, member))
#
# tree של תיקייה מקוננת נבנה דרך index זמני: update-index --cacheinfo + write-tree.
# קבצים שאינם UTF-8 נכנסים ל-code.jsonl כ-content_base64.
#
#   plumbing/add_member.sh <SRC> <GIT_DIR> <NAME> <DIR> <DESCRIPTION>
set -euo pipefail

SRC=${1:?SRC}
export GIT_DIR=${2:?GIT_DIR}
NAME=${3:?NAME}
DIR=${4:?DIR}
DESC=${5:?DESCRIPTION}
HERE=$(cd "$(dirname "$0")" && pwd)

export GIT_AUTHOR_NAME=${KIT_NAME:-elihu3tz}  GIT_AUTHOR_EMAIL=${KIT_EMAIL:-193601986+elihu3tz@users.noreply.github.com}
export GIT_COMMITTER_NAME=$GIT_AUTHOR_NAME  GIT_COMMITTER_EMAIL=$GIT_AUTHOR_EMAIL
export GIT_AUTHOR_DATE=${KIT_DATE:-2026-12-02T12:00:00+0000}
export GIT_COMMITTER_DATE=$GIT_AUTHOR_DATE

BASE=$(git rev-parse refs/heads/main)
LOG=$(mktemp)
git cat-file -p "$BASE:kitmember.jsonl" > "$LOG"
log() { python3 -I -c 'import json,sys; a=sys.argv[1:]; print(json.dumps(dict(zip(a[::2],a[1::2])),ensure_ascii=False))' "$@" >> "$LOG"; }

# ─────────── member: tree מקונן דרך index זמני ───────────
export GIT_INDEX_FILE=$(mktemp -u)
mapfile -t FILES < <(cd "$SRC/$DIR" && find . -type f | sed 's|^\./||' | LC_ALL=C sort)
for f in "${FILES[@]}"; do
  blob=$(git hash-object -w -- "$SRC/$DIR/$f")
  git update-index --add --cacheinfo "100644,$blob,$f"
  log op hash-object member "$NAME" path "$DIR/$f" blob "$blob" bytes "$(wc -c < "$SRC/$DIR/$f" | tr -d ' ')"
done
TREE=$(git write-tree)
rm -f "$GIT_INDEX_FILE"; unset GIT_INDEX_FILE
log op write-tree member "$NAME" tree "$TREE"
COMMIT=$(printf 'member: %s\n\n%s\n' "$NAME" "$DESC" | git commit-tree "$TREE")
git update-ref "refs/heads/member/$NAME" "$COMMIT"
log op commit-tree member "$NAME" tree "$TREE" commit "$COMMIT" ref "refs/heads/member/$NAME"

# ─────────── main' = Join(main + member, (main, member)) ───────────
MEMBERS_TREE=$( { git ls-tree "$BASE:members"; printf '040000 tree %s\t%s\n' "$TREE" "$NAME"; } | git mktree)
PLUMBING_TREE=$( { git ls-tree "$BASE:plumbing" | grep -v "	add_member.sh$"
                   printf '100644 blob %s\tadd_member.sh\n' "$(git hash-object -w -- "$0")"; } | git mktree)
log op mktree path members tree "$MEMBERS_TREE"
log op mktree path plumbing tree "$PLUMBING_TREE"

# code.jsonl: השורות הקיימות + שורה לכל קובץ חדש
CODE=$( { git cat-file -p "$BASE:code.jsonl"
          python3 -I - "$SRC/$DIR" "$GIT_DIR" "$NAME" "${FILES[@]}" <<'PY'
import base64, json, subprocess, sys
root, gitdir, name, files = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:]
for f in files:
    b = open(f"{root}/{f}", "rb").read()
    blob = subprocess.run(["git", "--git-dir", gitdir, "hash-object", f"{root}/{f}"],
                          capture_output=True, text=True, check=True).stdout.strip()
    row = {"member": name, "path": f"members/{name}/{f}", "blob": blob, "bytes": len(b)}
    try: row["content"] = b.decode("utf-8")
    except UnicodeDecodeError: row["content_base64"] = base64.b64encode(b).decode()
    print(json.dumps(row, ensure_ascii=False))
PY
        } )
CODE_BLOB=$(printf '%s\n' "$CODE" | git hash-object -w --stdin)

# מצב ביניים לחוקים: tree בלי ה-JSON המעודכן עדיין לא קיים — בונים את ה-tree הסופי ישר
build_top() {  # $1 = blob של kitmember.jsonl, $2 = blob של members.json
  { git ls-tree "$BASE" | grep -v -P "\t(members|plumbing|code\.jsonl|kitmember\.jsonl|members\.json)$"
    printf '040000 tree %s\tmembers\n' "$MEMBERS_TREE"
    printf '040000 tree %s\tplumbing\n' "$PLUMBING_TREE"
    printf '100644 blob %s\tcode.jsonl\n' "$CODE_BLOB"
    printf '100644 blob %s\tkitmember.jsonl\n' "$1"
    printf '100644 blob %s\tmembers.json\n' "$2"; } | git mktree
}
MSG=$(printf 'Join(main, member/%s)\n\nmain'"'"' = tree(main + members/%s) ⋈ parents(main, member/%s)\n' "$NAME" "$NAME" "$NAME")

# החוקים נבדקים על commit מועמד (אותו tree, אותם הורים), ואז ה-JSON נכתב פעם אחת
CAND_TOP=$(build_top "$(git hash-object -w --stdin < /dev/null)" "$(git hash-object -w --stdin < /dev/null)")
CAND=$(printf '%s' "$MSG" | git commit-tree "$CAND_TOP" -p "$BASE" -p "$COMMIT")
law() { log law "$1" ok "$2" detail "$3"; [[ $2 == true ]] || echo "LAW FAILED: $1 ($3)" >&2; }
eq() { [[ $1 == "$2" ]] && echo true || echo false; }
law "First(Join(main,$NAME))/members/$NAME == First(member/$NAME)" \
    "$(eq "$(git rev-parse "$CAND:members/$NAME")" "$(git rev-parse "$COMMIT^{tree}")")" "$TREE"
for m in $(git ls-tree --name-only "$BASE:members"); do
  law "First(Join(main,$NAME))/members/$m == First(main)/members/$m" \
      "$(eq "$(git rev-parse "$CAND:members/$m")" "$(git rev-parse "$BASE:members/$m")")" "$m"
done
law "Last(Join(main,$NAME)) == (main, member/$NAME)" \
    "$(eq "$(git rev-list --parents -n1 "$CAND" | cut -d' ' -f2-)" "$BASE $COMMIT")" "$BASE $COMMIT"
REJOIN=$(printf '%s' "$MSG" | git commit-tree "$(git rev-parse "$CAND^{tree}")" -p "$(git rev-parse "$CAND^1")" -p "$(git rev-parse "$CAND^2")")
law "Join(First(c), Last(c)) == c" "$(eq "$REJOIN" "$CAND")" "$REJOIN"
EMPTY=$(git hash-object -w -t tree /dev/null)
INV1=$(printf 'Invert(member/%s)\n' "$NAME" | git commit-tree "$EMPTY" -p "$COMMIT")
INV2=$(printf 'Invert(Invert(member/%s))\n' "$NAME" | git commit-tree "$TREE" -p "$INV1")
law "Invert(High)==Low: $NAME" "$(eq "$(git rev-parse "$INV1^{tree}")" "$EMPTY")" "$INV1"
law "Invert(Invert($NAME)) == $NAME (tree)" "$(eq "$(git rev-parse "$INV2^{tree}")" "$TREE")" "$INV2"

# members.json — המניפסט הקודם + ה-member החדש
PREV=$(mktemp)
git cat-file -p "$BASE:members.json" > "$PREV"
MANIFEST=$(python3 -I - "$PREV" "$LOG" "$NAME" "$BASE" "$COMMIT" <<'PY'
import json, sys
prev, log, name, base, commit = sys.argv[1:]
m = json.load(open(prev, encoding="utf-8"))
rows = [json.loads(l) for l in open(log, encoding="utf-8")]
mine = [r for r in rows if r.get("member") == name]
tree = next(r["tree"] for r in mine if r["op"] == "commit-tree")
m["members"][name] = {"branch": f"refs/heads/member/{name}", "tree": tree, "commit": commit,
                      "files": [{"path": r["path"], "blob": r["blob"], "bytes": int(r["bytes"])}
                                for r in mine if r["op"] == "hash-object"]}
m.setdefault("joins", []).append({"parents": [base, commit], "member": name})
laws = [r for r in rows if "law" in r]
m["laws"] = {"total": len(laws), "passed": sum(r["ok"] == "true" for r in laws)}
print(json.dumps(m, ensure_ascii=False, indent=2))
PY
)
TOP=$(build_top "$(git hash-object -w -- "$LOG")" "$(printf '%s\n' "$MANIFEST" | git hash-object -w --stdin)")
MAIN=$(printf '%s' "$MSG" | git commit-tree "$TOP" -p "$BASE" -p "$COMMIT")
git update-ref refs/heads/main "$MAIN" "$BASE"
rm -f "$LOG" "$PREV"

echo "member/$NAME=$COMMIT"
echo "main=$MAIN (parents: $BASE $COMMIT)"
echo "laws: $(git cat-file -p "$MAIN:kitmember.jsonl" | grep -c '"law"') total, $(git cat-file -p "$MAIN:kitmember.jsonl" | grep -c '"ok": "false"' || true) failed"
