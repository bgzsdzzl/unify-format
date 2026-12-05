# UNIFY Contributor License Agreement (CLA)

**Project:** UNIFY  
**Project License:** GNU Lesser General Public License v3.0 or later (**LGPL-3.0-or-later**), together with the **UNIFY Static Linking Exception** (see `LICENSE`, `COPYING.LESSER`, `NOTICE`). **Exception:** the two **example plugins** `integrations/blender/` + `integrations/unreal/UnifyImporter/` are **MIT** (not LGPL); contributions to them are under MIT, not the UNIFY Static Linking Exception. 
**Status:** This document is a formal contract. Review before signing. *Not legal advice; obtain review by qualified counsel before relying on it.*

---

## 0. Purpose (and why this CLA exists)

UNIFY ships a **Static Linking Exception** (GPL-3.0 §7 additional permission, "UNIFY Static Linking Exception"). An additional permission can only be granted by a **copyright holder**, and only for code that holder owns. So if a repository contains code contributed by third parties, that part can't be covered by the Project's exception unless **each contributor also grants the same exception for their own contribution**.

**The principal purpose of this CLA is therefore:** to obtain from every Contributor a grant that makes the **UNIFY Static Linking Exception effective across the entire repository**, including Contributor's additions, while keeping all Contributors' own rights intact.

This CLA does **not** change the base license (LGPL-3.0-or-later) and does **not** require assigning Contributor's copyright to the Project.

---

## 1. Definitions

- **"Project"** — UNIFY, its maintainers, and any copyright holder in the repository; includes any entity to which the Project is later assigned.
- **"You" / "Contributor"** — the individual or legal entity accepting this CLA. For a legal entity, an Authorized Representative accepts on its behalf.
- **"Contribution"** — any original work of authorship (code, documentation, shader source, tests, examples, assets, data, build files, etc.) intentionally **Submitted** for inclusion in the Project.
- **"Submit" / "Submission"** — delivering a Contribution to the Project by any means (pull request, patch, commit, issue, email, etc.).
- **"Project License"** — LGPL-3.0-or-later + UNIFY Static Linking Exception.
- **"UNIFY Static Linking Exception"** — the additional permission reproduced in `NOTICE` / §3 below.
- **"Licensed Recipient"** — any person receiving UNIFY or a combined work from the Project.

---

## 2. Copyright License Grant

1. You **retain ownership** of your Contributions and any copyright you hold in them.
2. You grant to the Project and to **all Licensed Recipients** a **perpetual, worldwide, non-exclusive, royalty-free, irrevocable, sublicensable, and transferable** copyright license to:
   - use, reproduce, prepare derivative works of, publicly display, publicly perform, distribute, and otherwise exploit your Contribution;
   - distribute your Contribution **under the Project License**; and
   - combine your Contribution with other works and distribute the combination under the Project License.
3. Nothing in this grant reduces or removes your own independent rights to use your Contribution for any purpose, including in other projects, under any terms you choose.

---

## 3. UNIFY Static Linking Exception — repository-wide

In addition to §2, you grant to the Project and **all Licensed Recipients**, **for your Contribution**, the following **additional permission** under GPL-3.0 §7, identical to the Project's exception and not narrowing it:

> **"Static Combination"** means a work combined with UNIFY (including your Contribution) by static linking, by incorporating UNIFY into a single executable or library, or by any other method that does not use a shared library mechanism. You (and the Project) grant that a Static Combination may be conveyed under terms of the recipient's choice on the same basis as a combined work using a suitable shared-library mechanism under LGPL §4(d)(1); in particular, for a Static Combination it is **not** required to: (a) provide Corresponding Application Code or object/source of the application; (b) provide UNIFY (or the combined work) in a relinkable/recombinable form under LGPL §4(d)(0); or (c) provide Installation Information under LGPL §4(e).
>
> The only conditions remain those the LGPL imposes on every combined work: give **prominent notice** that UNIFY is used and covered by the LGPL; accompany the work with copies of the **GNU GPL-3.0 and GNU LGPL-3.0** texts; and **do not restrict modification** of UNIFY portions of the work or reverse engineering for debugging such modification.
>
> This permission is **in addition to**, and does not limit, the LGPL.

This grant applies **repository-wide** (to official code **and** your Contribution) and is a **grant only**; it does not alter or weaken LGPL-3.0. It does **not** extend to third-party components (§7).

---

## 4. Patent License Grant

You grant to the Project and **all Licensed Recipients** a **perpetual, worldwide, non-exclusive, royalty-free, irrevocable** patent license to make, have made, use, offer to sell, sell, import, and otherwise transfer your Contribution, where the license applies only to **patent claims licensable by you** that are **necessarily infringed by your Contribution alone or by combination with the Project**.

If **you** or any entity controlling you initiate patent litigation alleging that the Project or any Contribution infringes a patent, the patent licenses granted under this CLA **terminate** as of the filing date.

---

## 5. Your Representations and Warranties

You represent and warrant that:

1. **Originality & authority.** Each Contribution is your **original creation**, or you have sufficient rights/authority to grant all rights herein; you are legally entitled; no third party has restricted, pre-empted, or exclusive claims inconsistent with this CLA.
2. **No third-party infringement.** To the best of your knowledge, each Contribution does **not infringe** any third party's copyright, patent, trademark, trade secret, or other right, and does not contain confidential or privileged material you are not authorized to disclose.
3. **Employment / contract.** If you are employed or engaged, you have permission from your employer / principal, or you own the relevant rights.
4. **Accuracy.** The information you provide (name, contact, signature, corporate authority) is true and accurate.

---

## 6. Third-Party Material

If a Contribution includes material you did **not** create, you must:

1. identify it clearly (source, author, license) and keep all required notices;
2. ensure it is under a license **compatible** with the Project License (e.g. public domain, MIT, BSD, Apache-2.0, GPL/LGPL-3.0-compatible); and
3. **not** include material under a license incompatible with distribution under the Project License, nor add extra restrictions.

You may **not** submit third-party material that would prevent the Project from applying §3 repository-wide.

---

## 7. Scope of the Static Linking Exception vs. Third-Party Components (honest boundary)

§3 makes the UNIFY Static Linking Exception effective for **UNIFY's own code in this repository (including your Contributions)**. It does **not** extend to **bundled third-party components**, which remain under their own licenses:

- `stb_image` / `stb_image_write` — **public domain** (no restriction);
- `LZMA SDK` — **public domain** (no restriction);
- `KTX-Software` — **Apache-2.0**, shipped as a **separate binary CLI** (not statically linked into UNIFY); see `third_party/ktx`. UNIFY's exception does not cover it.

You may not remove, relicense, or grant rights in third-party components, and third-party components are not made subject to §3. Their presence does not defeat repository-wide effectiveness for UNIFY's own code.

---

## 8. No Warranty; As-Is

Your Contributions are provided **"AS IS", WITHOUT WARRANTY OF ANY KIND**, express or implied (including merchantability, fitness for a particular purpose, title, or non-infringement). You are **not required** to provide support. The Project may accept or reject any Contribution at its discretion.

---

## 9. No Obligation; Consideration

The Project is **not obligated** to use, merge, or retain any Contribution. Consideration for this CLA is your Contribution and the grants herein; no monetary payment is required.

---

## 10. Notice of Changes / Inaccuracies

You agree to **promptly notify** the Project in writing if any fact or circumstance occurs that would make any representation, grant, or information in this CLA **inaccurate or no longer true**.

---

## 11. Moral Rights

To the extent permitted by law, you waive, and agree not to assert against the Project or Licensed Recipients, any **moral rights** (e.g. rights of attribution-integrity) in your Contribution that would prevent exercising the rights granted; you consent to reasonable modification for integration and distribution. Attribution may be preserved where reasonable, but no moral right may restrict licensing under this CLA.

---

## 12. Individual vs. Corporate

### A. Individual Contributor
A natural person accepting for personal Contributions. See **Appendix A**.

### B. Corporate Contributor
A legal entity ("Corporation"). An **Authorized Representative** with authority accepts on behalf of the Corporation; Contributions by listed or later-added employees/contractors authorized by the Corporation are covered; the representative warrants authority and manages the authorized list. See **Appendix B**.

---

## 13. Acceptance

Acceptance may be recorded by signed copy, electronic signature, or `Signed-off-by` / explicit acceptance message referencing this CLA version, at the Project's direction. Until accepted, Contributions cannot be merged.

---

## Appendix A — Individual CLA (sign)

```
Contributor full name: ____________________________

Email: __________________________________________

GitHub / VCS username (if any): _________________

Mailing address (optional): _____________________

I accept this UNIFY CLA, including the repository-wide
UNIFY Static Linking Exception grant in §3.

Signature: _________________________________

Date: _____________________________________

CLA version: UNIFY-CLA-1.0
```

## Appendix B — Corporate CLA (sign)

```
Corporation legal name: _________________________

Corporation address: ___________________________

Authorized representative name: ________________

Authorized representative title: _______________

Email: _________________________________________

Authorized contributors (names / usernames; may be updated in writing):
______________________________________________
______________________________________________

The Corporation accepts this UNIFY CLA, including the repository-wide
UNIFY Static Linking Exception grant in §3, for Contributions by authorized
contributors, and warrants authority to grant all rights herein.

Signature: _________________________________

Date: _____________________________________

CLA version: UNIFY-CLA-1.0
```

---

*Not legal advice. This template is provided for convenience; qualified counsel should review it for your jurisdiction and use.*
