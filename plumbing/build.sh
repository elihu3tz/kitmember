#!/usr/bin/env bash
# plumbing/build.sh — בונה את kitmember מ-plumbing בלבד.
#
#   Join(a, b)   = git commit-tree <tree> -p <parent>…     commit = tree ⋈ parents
#   First(c)     = git rev-parse c^{tree}
#   Last(c)      = git rev-list --parents -n1 c           (ההורים)
#   Split(c)     = git cat-file -p c                      (tree + parents)
#   Invert(c)    = commit שה-tree שלו הוא ה-tree של ההורה   (revert)
#   High / Low   = tree של member / ה-tree הריק
#
# כל ה-commits דטרמיניסטיים (תאריך וזהות קבועים): אותו קלט ⇒ אותם SHA.
#
#   plumbing/build.sh <SRC> <GIT_DIR> <LOG.jsonl>
set -euo pipefail

SRC=${1:?SRC}
export GIT_DIR=${2:?GIT_DIR}
LOG=${3:?LOG}
: > "$LOG"

export GIT_AUTHOR_NAME=${KIT_NAME:-elihu3tz}  GIT_AUTHOR_EMAIL=${KIT_EMAIL:-193601986+elihu3tz@users.noreply.github.com}
export GIT_COMMITTER_NAME=$GIT_AUTHOR_NAME  GIT_COMMITTER_EMAIL=$GIT_AUTHOR_EMAIL
export GIT_AUTHOR_DATE=${KIT_DATE:-2026-12-02T12:00:00+0000}
export GIT_COMMITTER_DATE=$GIT_AUTHOR_DATE

TRAILER=''

log() { python3 -I -c 'import json,sys; a=sys.argv[1:]; print(json.dumps(dict(zip(a[::2],a[1::2])),ensure_ascii=False))' "$@" >> "$LOG"; }

# ─────────── members: שם → קבצים ───────────
MEMBERS=(functional calculus kit-cs marshal-c originals artifacts)
declare -A FILES=(
  [functional]="functional/FunctionalAssertKit.hpp functional/Differential.hpp functional/main.cc"
  [calculus]="calculus.cc calculus_extras.cpp"
  [kit-cs]="kit/Kit.csproj kit/Source.cs kit/Similarity.cs kit/Not.cs kit/SoftWrap.cs kit/FunctionalAssertKit.cs kit/KitLaws.cs kit/KitImport.cs"
  [marshal-c]="marshal/differential_marshal.h marshal/marshal_laws.h marshal/marshal_kit.c"
  [originals]="originals/Uni.cc.txt"
  [artifacts]="all_code.yaml"
)
declare -A DESC=(
  [functional]="FunctionalAssertKit + Differential (C++20): Join/First/Last/Split/Invert"
  [calculus]="calculus.cc + calculus_extras.cpp: bit-shape calculus"
  [kit-cs]="C# kit: cosine, NOT(cc), NOT(cpp), soft-wrap, functional laws"
  [marshal-c]="C marshal: differential_marshal.h + laws + kit"
  [originals]="original upload Uni.cc"
  [artifacts]="all_code.yaml: all code, YAML soft-wrap"
)

EMPTY=$(git hash-object -w -t tree /dev/null)
declare -A TREE COMMIT

# ─────────── member = Join(tree, ∅) ───────────
for m in "${MEMBERS[@]}"; do
  list=""
  for f in ${FILES[$m]}; do
    blob=$(git hash-object -w -- "$SRC/$f")
    log op hash-object member "$m" path "$f" blob "$blob" bytes "$(wc -c < "$SRC/$f" | tr -d ' ')"
    list+=$(printf '100644 blob %s\t%s' "$blob" "$(basename "$f")")$'\n'
  done
  TREE[$m]=$(printf '%s' "$list" | git mktree)
  log op mktree member "$m" tree "${TREE[$m]}"
  COMMIT[$m]=$(printf 'member: %s\n\n%s%s\n' "$m" "${DESC[$m]}" "$TRAILER" | git commit-tree "${TREE[$m]}")
  git update-ref "refs/heads/member/$m" "${COMMIT[$m]}"
  log op commit-tree member "$m" tree "${TREE[$m]}" commit "${COMMIT[$m]}" ref "refs/heads/member/$m"
done

# ─────────── main₁ = Join(members) : tree ⋈ parents ───────────
mlist=""
for m in "${MEMBERS[@]}"; do mlist+=$(printf '040000 tree %s\t%s' "${TREE[$m]}" "$m")$'\n'; done
MEMBERS_TREE=$(printf '%s' "$mlist" | git mktree)
SCRIPT_BLOB=$(git hash-object -w -- "$0")
PLUMBING_TREE=$(printf '100644 blob %s\tbuild.sh\n' "$SCRIPT_BLOB" | git mktree)
TOP=$(printf '040000 tree %s\tmembers\n040000 tree %s\tplumbing\n' "$MEMBERS_TREE" "$PLUMBING_TREE" | git mktree)
log op mktree path members tree "$MEMBERS_TREE"
log op mktree path plumbing tree "$PLUMBING_TREE"
log op mktree path / tree "$TOP"

MSG1=$(printf 'Join(members)\n\nmain = tree(members/*, plumbing) ⋈ parents(member/*)%s' "$TRAILER")
PARENTS=()
for m in "${MEMBERS[@]}"; do PARENTS+=(-p "${COMMIT[$m]}"); done
MAIN1=$(printf '%s\n' "$MSG1" | git commit-tree "$TOP" "${PARENTS[@]}")
log op commit-tree ref main tree "$TOP" commit "$MAIN1" parents "$(for m in "${MEMBERS[@]}"; do printf '%s ' "${COMMIT[$m]}"; done | sed 's/ $//')"

# ─────────── חוקים, בדיקה ב-plumbing ───────────
law() { log law "$1" ok "$2" detail "$3"; [[ $2 == true ]] || echo "LAW FAILED: $1 ($3)" >&2; }
eq() { [[ $1 == "$2" ]] && echo true || echo false; }

# Projection: First(Join(a,b)) == a
law "First(main) == tree" "$(eq "$(git rev-parse "$MAIN1^{tree}")" "$TOP")" "$TOP"
for m in "${MEMBERS[@]}"; do
  law "First(Join(members))/$m == First(member/$m)" \
      "$(eq "$(git rev-parse "$MAIN1:members/$m")" "$(git rev-parse "${COMMIT[$m]}^{tree}")")" "${TREE[$m]}"
done
# Projection: Last(Join(a,b)) == b
want=$(for m in "${MEMBERS[@]}"; do printf '%s ' "${COMMIT[$m]}"; done | sed 's/ $//')
got=$(git rev-list --parents -n1 "$MAIN1" | cut -d' ' -f2-)
law "Last(main) == parents(member/*)" "$(eq "$got" "$want")" "$got"
# Identity: Split(p) == p  — cat-file מחזיר בדיוק את ה-tree וההורים
split_tree=$(git cat-file -p "$MAIN1" | sed -n 's/^tree //p')
split_parents=$(git cat-file -p "$MAIN1" | sed -n 's/^parent //p' | tr '\n' ' ' | sed 's/ $//')
law "Split(main) == (tree, parents)" "$( [[ $split_tree == "$TOP" && $split_parents == "$want" ]] && echo true || echo false)" "cat-file"
# Reconstruction: Join(First(p), Last(p)) == p  — אותו SHA
REJOIN_PARENTS=()
for p in $got; do REJOIN_PARENTS+=(-p "$p"); done
REJOIN=$(printf '%s\n' "$MSG1" | git commit-tree "$(git rev-parse "$MAIN1^{tree}")" "${REJOIN_PARENTS[@]}")
law "Join(First(main), Last(main)) == main" "$(eq "$REJOIN" "$MAIN1")" "$REJOIN"
# Involution: Invert(Invert(c)) == c ; Invert(High) == Low ; Invert(Low) == High
for m in "${MEMBERS[@]}"; do
  INV1=$(printf 'Invert(member/%s)\n' "$m" | git commit-tree "$EMPTY" -p "${COMMIT[$m]}")
  INV2=$(printf 'Invert(Invert(member/%s))\n' "$m" | git commit-tree "$(git rev-parse "${COMMIT[$m]}^{tree}")" -p "$INV1")
  law "Invert(High)==Low: $m" "$(eq "$(git rev-parse "$INV1^{tree}")" "$EMPTY")" "$INV1"
  law "Invert(Low)==High: $m" "$(eq "$(git rev-parse "$INV2^{tree}")" "${TREE[$m]}")" "$INV2"
  law "Invert(Invert($m)) == $m (tree)" "$(eq "$(git rev-parse "$INV2^{tree}")" "$(git rev-parse "${COMMIT[$m]}^{tree}")")" "$INV2"
done

# ─────────── מצרפים JSON/JSONL: main₂ = Join(main₁ + attach, main₁) ───────────
CODE=$(python3 -I - "$SRC" "$GIT_DIR" "${MEMBERS[@]}" <<'PY'
import json, subprocess, sys
src, gitdir, members = sys.argv[1], sys.argv[2], sys.argv[3:]
files = {
 "functional": "functional/FunctionalAssertKit.hpp functional/Differential.hpp functional/main.cc",
 "calculus": "calculus.cc calculus_extras.cpp",
 "kit-cs": "kit/Kit.csproj kit/Source.cs kit/Similarity.cs kit/Not.cs kit/SoftWrap.cs kit/FunctionalAssertKit.cs kit/KitLaws.cs kit/KitImport.cs",
 "marshal-c": "marshal/differential_marshal.h marshal/marshal_laws.h marshal/marshal_kit.c",
 "originals": "originals/Uni.cc.txt",
 "artifacts": "all_code.yaml",
}
for m in members:
    for f in files[m].split():
        b = open(f"{src}/{f}", "rb").read()
        blob = subprocess.run(["git", "--git-dir", gitdir, "hash-object", f"{src}/{f}"],
                              capture_output=True, text=True, check=True).stdout.strip()
        print(json.dumps({"member": m, "path": f"members/{m}/{f.split('/')[-1]}", "blob": blob,
                          "bytes": len(b), "content": b.decode("utf-8")}, ensure_ascii=False))
PY
)
CODE_BLOB=$(printf '%s\n' "$CODE" | git hash-object -w --stdin)
LOG_BLOB=$(git hash-object -w -- "$LOG")
MANIFEST=$(python3 -I - "$LOG" <<'PY'
import json, sys
rows = [json.loads(l) for l in open(sys.argv[1], encoding="utf-8")]
members = {}
for r in rows:
    if r.get("op") == "commit-tree" and "member" in r:
        members[r["member"]] = {"branch": r["ref"], "tree": r["tree"], "commit": r["commit"], "files": []}
for r in rows:
    if r.get("op") == "hash-object":
        members[r["member"]]["files"].append({"path": r["path"], "blob": r["blob"], "bytes": int(r["bytes"])})
main = next(r for r in rows if r.get("op") == "commit-tree" and r.get("ref") == "main")
laws = [r for r in rows if "law" in r]
print(json.dumps({
  "repo": "kitmember",
  "plumbing": {"join": "commit-tree", "first": "rev-parse ^{tree}", "last": "rev-list --parents",
               "split": "cat-file -p", "invert": "commit-tree <parent tree> -p <c>"},
  "main": {"commit": main["commit"], "tree": main["tree"], "parents": main["parents"].split()},
  "members": members,
  "laws": {"total": len(laws), "passed": sum(r["ok"] == "true" for r in laws)},
}, ensure_ascii=False, indent=2))
PY
)
MANIFEST_BLOB=$(printf '%s\n' "$MANIFEST" | git hash-object -w --stdin)

TOP2=$( { git ls-tree "$TOP"
          printf '100644 blob %s\tcode.jsonl\n' "$CODE_BLOB"
          printf '100644 blob %s\tkitmember.jsonl\n' "$LOG_BLOB"
          printf '100644 blob %s\tmembers.json\n' "$MANIFEST_BLOB"; } | git mktree)
MAIN2=$(printf 'Attach: code.jsonl, kitmember.jsonl, members.json\n\nJSON/JSONL of Join(members), its plumbing log and laws%s\n' "$TRAILER" \
        | git commit-tree "$TOP2" -p "$MAIN1")
git update-ref refs/heads/main "$MAIN2"

echo "main₁=$MAIN1"
echo "main₂=$MAIN2"
echo "laws: $(grep -c '"law"' "$LOG") checked, $(grep -c '"ok": "false"' "$LOG" || true) failed"
