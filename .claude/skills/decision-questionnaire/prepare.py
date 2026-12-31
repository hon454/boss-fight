"""질문지 폴더를 게시할 수 있는 상태로 만든다.

    python prepare.py <질문지 폴더>

하는 일은 셋이다.
1. 스킬 폴더의 template.html을 <질문지 폴더>/index.html로 복사한다.
2. questions.json과 자료 파일을 검사한다.
3. 통과하면 게시할 파일 목록을 JSON으로 출력한다. 실패하면 이유를 출력하고 1로 끝난다.
"""
import json
import re
import shutil
import sys
from pathlib import Path

TOTAL_LIMIT = 50 * 1024 * 1024  # 게시 한 번의 한도는 64MiB다. 여유를 둔다.
FILE_WARN = 8 * 1024 * 1024
MEDIA_EXT = {".mp4", ".webm", ".png", ".jpg", ".jpeg", ".gif", ".webp"}
ID_RE = re.compile(r"^[a-z][a-z0-9-]*$")


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 1
    folder = Path(sys.argv[1]).resolve()
    data_path = folder / "questions.json"
    if not data_path.is_file():
        print(f"questions.json이 없다: {data_path}")
        return 1
    try:
        data = json.loads(data_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as e:
        print(f"questions.json을 읽지 못했다: {e}")
        return 1

    errors, warnings = [], []
    if not ID_RE.match(str(data.get("id", ""))):
        errors.append("id는 영문 소문자로 시작하고 소문자, 숫자, 하이픈만 쓴다")
    for key in ("title", "lead"):
        if not str(data.get(key, "")).strip():
            errors.append(f"{key}가 비었다")
    questions = data.get("questions") or []
    if not questions:
        errors.append("questions가 비었다")

    media, seen_q = [], set()
    for n, q in enumerate(questions, 1):
        qid = str(q.get("id", ""))
        where = f"질문 {n}({qid})"
        if not ID_RE.match(qid):
            errors.append(f"{where}: id는 영문 소문자로 시작하고 소문자, 숫자, 하이픈만 쓴다")
        if qid in seen_q:
            errors.append(f"{where}: id가 겹친다")
        seen_q.add(qid)
        for key in ("title", "intro"):
            if not str(q.get(key, "")).strip():
                errors.append(f"{where}: {key}가 비었다")
        options = q.get("options") or []
        if len(options) < 2:
            errors.append(f"{where}: 선택지가 둘보다 적다")
        keys = [str(o.get("key", "")) for o in options]
        if len(set(keys)) != len(keys) or "" in keys or "기타" in keys:
            errors.append(f"{where}: 선택지의 key는 겹치지 않아야 하고 '기타'는 틀이 넣는다")
        for o in options:
            if not str(o.get("title", "")).strip():
                errors.append(f"{where}: 선택지 {o.get('key')}의 title이 비었다")
        if sum(1 for o in options if o.get("recommended")) != 1:
            errors.append(f"{where}: 추천(recommended)은 정확히 하나여야 한다")
        if not q.get("why"):
            errors.append(f"{where}: 추천 근거(why)가 비었다")
        if "unknown" not in q:
            errors.append(f"{where}: unknown이 없다. 확인하지 못한 것이 없으면 빈 목록을 쓴다")
        for m in q.get("media") or []:
            src = str(m.get("src", ""))
            path = (folder / src).resolve()
            if folder not in path.parents:
                errors.append(f"{where}: 자료가 질문지 폴더 밖에 있다: {src}")
            elif not path.is_file():
                errors.append(f"{where}: 자료 파일이 없다: {src}")
            elif path.suffix.lower() not in MEDIA_EXT:
                errors.append(f"{where}: 쓸 수 없는 형식이다: {src}")
            else:
                media.append((src, path))
                if path.stem.endswith("_slow"):
                    warnings.append(f"{where}: 느린 재생본은 넣지 않는다. 배속 버튼을 쓴다: {src}")
            if not str(m.get("caption", "")).strip():
                errors.append(f"{where}: 자료의 caption이 비었다: {src}")

    template = Path(__file__).with_name("template.html")
    shutil.copyfile(template, folder / "index.html")

    files = [("index.html", folder / "index.html"), ("questions.json", data_path)]
    files += sorted(set(media))
    total = sum(p.stat().st_size for _, p in files)
    for src, p in files:
        if p.stat().st_size > FILE_WARN:
            warnings.append(f"{src}가 {p.stat().st_size / 1048576:.1f}MiB다. 줄인다")
    if total > TOTAL_LIMIT:
        errors.append(f"전체가 {total / 1048576:.1f}MiB다. 50MiB 안으로 줄인다")

    for w in warnings:
        print("주의:", w)
    if errors:
        for e in errors:
            print("오류:", e)
        return 1
    print(f"통과. 질문 {len(questions)}개, 자료 {len(set(media))}개, 전체 {total / 1048576:.1f}MiB")
    print(json.dumps([{"as": s.replace("\\", "/"), "path": str(p)} for s, p in files], ensure_ascii=False, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
