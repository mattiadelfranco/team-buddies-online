#!/usr/bin/env python3
"""upstream_snapshot.py - writes what happens in another GitHub repository (the upstream of this fork) as files.

usage: python3 tools/upstream_snapshot.py OWNER/REPO OUTDIR

Writes OUTDIR/README.md (to read: recent commits of the default branch, open pull requests, pull requests and issues
closed recently, releases, each with its last comments) and OUTDIR/snapshot.json (the same, more of it, for scripts).
Only values that change when something happens upstream are written (no time of the run, no download counts), so a
new commit of the files means something changed. GITHUB_TOKEN, when set, is sent (a higher rate limit).
Used by .github/workflows/upstream-mirror.yml; standard library only.
"""
import datetime
import json
import os
import sys
import urllib.error
import urllib.parse
import urllib.request

API = "https://api.github.com"
RECENT_DAYS = 60       # closed pull requests and issues updated in these days are listed
COMMITS = 30           # commits of the default branch listed
RELEASES = 10
KEEP_COMMENTS = 30     # comments kept per pull request / issue in snapshot.json (the last ones)
SHOW_COMMENTS = 8      # of which shown in README.md
TEXT_JSON = 8000       # longest body kept in snapshot.json
TEXT_MD = 1200         # longest body shown in README.md


def get(path, **params):
    """One GET of the REST API; a list endpoint is followed for every page (100 per page)."""
    out = None
    page = 1
    while True:
        q = dict(params)
        paged = q.pop("_pages", 1)
        if paged:
            q.setdefault("per_page", 100)
            q["page"] = page
        url = "%s/%s?%s" % (API, path, urllib.parse.urlencode(q))
        req = urllib.request.Request(url, headers={
            "Accept": "application/vnd.github+json",
            "X-GitHub-Api-Version": "2022-11-28",
            "User-Agent": "upstream-snapshot",
        })
        tok = os.environ.get("GITHUB_TOKEN")
        if tok:
            req.add_header("Authorization", "Bearer " + tok)
        try:
            with urllib.request.urlopen(req, timeout=60) as r:
                data = json.load(r)
        except urllib.error.HTTPError as e:
            sys.exit("GET %s: HTTP %d %s" % (url, e.code, e.read()[:300].decode("utf-8", "replace")))
        if not isinstance(data, list):
            return data
        out = (out or []) + data
        if not paged or len(data) < q["per_page"] or page >= paged:
            return out
        page += 1


def cut(text, n):
    text = (text or "").replace("\r\n", "\n").strip()
    return text if len(text) <= n else text[:n].rstrip() + " [...]"


def login(u):
    return (u or {}).get("login") or "?"


def comments_of(repo, number, is_pr):
    """Conversation comments, and for a pull request its reviews and code comments, oldest first, the last ones."""
    out = []
    for c in get("repos/%s/issues/%d/comments" % (repo, number), _pages=5):
        out.append({"kind": "comment", "user": login(c.get("user")), "at": c["created_at"],
                    "body": cut(c.get("body"), TEXT_JSON), "url": c["html_url"]})
    if is_pr:
        for r in get("repos/%s/pulls/%d/reviews" % (repo, number), _pages=5):
            if r.get("state") == "PENDING":
                continue
            out.append({"kind": "review " + r["state"].lower(), "user": login(r.get("user")),
                        "at": r.get("submitted_at") or "", "body": cut(r.get("body"), TEXT_JSON),
                        "url": r["html_url"]})
        for c in get("repos/%s/pulls/%d/comments" % (repo, number), _pages=5):
            out.append({"kind": "code comment", "user": login(c.get("user")), "at": c["created_at"],
                        "path": c.get("path"), "line": c.get("line") or c.get("original_line"),
                        "body": cut(c.get("body"), TEXT_JSON), "url": c["html_url"]})
    out.sort(key=lambda c: (c["at"], c["url"]))
    return out[-KEEP_COMMENTS:]


def main():
    if len(sys.argv) != 3 or "/" not in sys.argv[1]:
        sys.exit(__doc__)
    repo, outdir = sys.argv[1], sys.argv[2]
    since = (datetime.datetime.now(datetime.timezone.utc)
             - datetime.timedelta(days=RECENT_DAYS)).strftime("%Y-%m-%dT%H:%M:%SZ")

    info = get("repos/" + repo)
    branch = info["default_branch"]
    commits = [{"sha": c["sha"], "date": c["commit"]["committer"]["date"],
                "author": (c.get("author") or {}).get("login") or c["commit"]["author"]["name"],
                "message": cut(c["commit"]["message"], TEXT_JSON)}
               for c in get("repos/%s/commits" % repo, sha=branch, per_page=COMMITS, _pages=1)]

    pulls = {}
    for p in get("repos/%s/pulls" % repo, state="open", _pages=10):
        pulls[p["number"]] = p
    for p in get("repos/%s/pulls" % repo, state="closed", sort="updated", direction="desc", _pages=3):
        if p["updated_at"] >= since:
            pulls[p["number"]] = p
    prs = []
    for n in sorted(pulls, reverse=True):
        p = pulls[n]
        prs.append({"number": n, "title": p["title"], "state": p["state"], "draft": bool(p.get("draft")),
                    "user": login(p.get("user")), "created_at": p["created_at"], "updated_at": p["updated_at"],
                    "closed_at": p.get("closed_at"), "merged_at": p.get("merged_at"),
                    "head": p["head"]["label"], "head_sha": p["head"]["sha"], "base": p["base"]["ref"],
                    "url": p["html_url"], "body": cut(p.get("body"), TEXT_JSON),
                    "comments": comments_of(repo, n, True)})

    issues = []
    for i in get("repos/%s/issues" % repo, state="all", since=since, sort="updated", direction="desc", _pages=3):
        if "pull_request" in i or (i["state"] == "closed" and (i.get("closed_at") or "") < since):
            continue
        issues.append({"number": i["number"], "title": i["title"], "state": i["state"],
                       "user": login(i.get("user")), "created_at": i["created_at"], "updated_at": i["updated_at"],
                       "closed_at": i.get("closed_at"), "labels": sorted(l["name"] for l in i.get("labels", [])),
                       "url": i["html_url"], "body": cut(i.get("body"), TEXT_JSON),
                       "comments": comments_of(repo, i["number"], False)})
    issues.sort(key=lambda i: -i["number"])

    releases = [{"tag": r["tag_name"], "name": r.get("name") or "", "draft": r["draft"],
                 "prerelease": r["prerelease"], "published_at": r.get("published_at"),
                 "target": r.get("target_commitish"), "url": r["html_url"], "body": cut(r.get("body"), TEXT_JSON),
                 "assets": [{"name": a["name"], "size": a["size"], "url": a["browser_download_url"]}
                            for a in r.get("assets", [])]}
                for r in get("repos/%s/releases" % repo, per_page=RELEASES, _pages=1)]
    tags = [{"name": t["name"], "sha": t["commit"]["sha"]}
            for t in get("repos/%s/tags" % repo, per_page=30, _pages=1)]

    snap = {"repository": repo, "default_branch": branch, "head": commits[0]["sha"] if commits else None,
            "recent_days": RECENT_DAYS, "commits": commits, "pull_requests": prs, "issues": issues,
            "releases": releases, "tags": tags}
    os.makedirs(outdir, exist_ok=True)
    with open(os.path.join(outdir, "snapshot.json"), "w", encoding="utf-8") as f:
        json.dump(snap, f, indent=1, ensure_ascii=False)
        f.write("\n")
    with open(os.path.join(outdir, "README.md"), "w", encoding="utf-8") as f:
        f.write(markdown(snap))


def day(ts):
    return (ts or "")[:16].replace("T", " ")


def quote(text):
    text = cut(text, TEXT_MD)
    return "\n".join("> " + l if l else ">" for l in text.split("\n")) + "\n" if text else ""


def md_comments(cs):
    if not cs:
        return ""
    lines = ["Last comments%s:\n" % (" (%d shown of %d kept)" % (SHOW_COMMENTS, len(cs))
                                      if len(cs) > SHOW_COMMENTS else "")]
    for c in cs[-SHOW_COMMENTS:]:
        where = " on `%s:%s`" % (c["path"], c["line"]) if c.get("path") else ""
        lines.append("- %s **%s**, %s%s ([link](%s))\n" % (day(c["at"]), c["user"], c["kind"], where, c["url"]))
        q = quote(c["body"])
        if q:
            lines.append("\n" + "\n".join("  " + l for l in q.rstrip("\n").split("\n")) + "\n\n")
    return "".join(lines) + "\n"


def markdown(s):
    repo = s["repository"]
    o = ["# Upstream: %s\n\n" % repo,
         "Written by `.github/workflows/upstream-mirror.yml` (`tools/upstream_snapshot.py`): the history of this "
         "branch says when each change upstream was seen. Upstream's `%s` is mirrored on the branch `upstream-main`; "
         "everything below is also in `snapshot.json`. Closed pull requests and issues: updated in the last %d days.\n\n"
         % (s["default_branch"], s["recent_days"])]
    o.append("## `%s`: last %d commits\n\n" % (s["default_branch"], len(s["commits"])))
    for c in s["commits"]:
        o.append("- `%s` %s %s: %s\n" % (c["sha"][:9], day(c["date"]), c["author"], c["message"].split("\n")[0]))
    o.append("\n")

    open_prs = [p for p in s["pull_requests"] if p["state"] == "open"]
    closed = [p for p in s["pull_requests"] if p["state"] != "open"]
    for title, group in (("Open pull requests", open_prs), ("Closed pull requests", closed)):
        o.append("## %s (%d)\n\n" % (title, len(group)))
        for p in group:
            if p["merged_at"]:
                st = "merged %s" % day(p["merged_at"])
            elif p["state"] == "closed":
                st = "closed without merge %s" % day(p["closed_at"])
            else:
                st = "draft" if p["draft"] else "open"
            o.append("### [#%d](%s) %s\n\n" % (p["number"], p["url"], p["title"]))
            o.append("%s, by %s, `%s` into `%s`, opened %s, updated %s\n\n"
                     % (st, p["user"], p["head"], p["base"], day(p["created_at"]), day(p["updated_at"])))
            o.append(quote(p["body"]) + "\n" if p["body"] else "")
            o.append(md_comments(p["comments"]))
    o.append("## Issues (%d)\n\n" % len(s["issues"]))
    for i in s["issues"]:
        st = "open" if i["state"] == "open" else "closed %s" % day(i["closed_at"])
        o.append("### [#%d](%s) %s\n\n%s, by %s, opened %s, updated %s%s\n\n"
                 % (i["number"], i["url"], i["title"], st, i["user"], day(i["created_at"]), day(i["updated_at"]),
                    ", labels: " + ", ".join(i["labels"]) if i["labels"] else ""))
        o.append(quote(i["body"]) + "\n" if i["body"] else "")
        o.append(md_comments(i["comments"]))
    o.append("## Releases (%d)\n\n" % len(s["releases"]))
    for r in s["releases"]:
        flags = ", ".join(x for x, on in (("draft", r["draft"]), ("pre-release", r["prerelease"])) if on)
        o.append("### [%s](%s) %s\n\npublished %s%s, assets: %s\n\n"
                 % (r["tag"], r["url"], r["name"], day(r["published_at"]) or "-", ", " + flags if flags else "",
                    ", ".join("%s (%d KB)" % (a["name"], a["size"] // 1024) for a in r["assets"]) or "none"))
        o.append(quote(r["body"]) + "\n" if r["body"] else "")
    o.append("## Tags\n\n" + "".join("- `%s` %s\n" % (t["name"], t["sha"][:9]) for t in s["tags"]))
    return "".join(o)


if __name__ == "__main__":
    main()
