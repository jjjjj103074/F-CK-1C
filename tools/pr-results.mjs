import {createHash} from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';

const workflowPath = '.github/workflows/pr-native.yml';
const requiredJobs = ['PR / 提交檢查', 'PR / 合併檢查', 'PR / 檢查結果'];
const lifetime = 7 * 24 * 60 * 60 * 1000;

/** 判斷 PR 事件是否只修改標題或描述 */
export function metadataOnly(payload) {
    const fields = Object.keys(payload.changes ?? {});
    return payload.action === 'edited' && fields.length > 0
        && fields.every(field => ['title', 'body'].includes(field));
}

/** 依 PR 來源、目標版本與執行次數組成驗證憑證名稱 */
export function receiptName(pr, attempt) {
    const target = createHash('sha256').update(pr.base.ref).digest('hex');
    return `native-v1-pr${pr.number}-${pr.head.sha}-${pr.base.sha}-${target}-a${attempt}`;
}

/** 建立指定儲存庫的工作流程執行、工作與產物查詢 */
function api(github, context) {
    const params = context.repo;
    return {
        run: async id => (await github.request('GET /repos/{owner}/{repo}/actions/runs/{run_id}',
            {...params, run_id: id})).data,
        /** 依目前執行的工作流程與來源 SHA 查詢完整執行紀錄 */
        async runs(current) {
            const runs = [];
            // 搜尋範圍必須涵蓋可能推翻既有結果的失敗執行
            for (let page = 1; page <= 10; page++) {
                const {data} = await github.request('GET /repos/{owner}/{repo}/actions/workflows/{workflow_id}/runs',
                    {...params, workflow_id: current.workflow_id, event: 'pull_request',
                        head_sha: context.payload.pull_request.head.sha, per_page: 100, page});
                if (data.total_count > 1000) throw new Error('驗證歷史超出可查證範圍。');
                runs.push(...data.workflow_runs);
                if (runs.length >= data.total_count) return runs;
            }
            throw new Error('驗證歷史不完整。');
        },
        jobs: run => github.paginate('GET /repos/{owner}/{repo}/actions/runs/{run_id}/attempts/{attempt_number}/jobs',
            {...params, run_id: run.id, attempt_number: run.run_attempt, per_page: 100}),
        artifacts: run => github.paginate('GET /repos/{owner}/{repo}/actions/runs/{run_id}/artifacts',
            {...params, run_id: run.id, per_page: 100}),
    };
}

/** 判斷其他執行是否屬於相同工作流程、PR 與來源提交 */
function samePullRequest(run, current, pr) {
    return run.id !== current.id
        && run.workflow_id === current.workflow_id && run.path === workflowPath
        && run.event === 'pull_request' && run.head_sha === pr.head.sha
        && run.head_repository?.full_name === pr.head.repo.full_name
        && run.pull_requests?.some(item => item.number === pr.number);
}

/** 檢查驗證規劃中指定步驟是否成功 */
function passedStep(jobs, name) {
    return jobs.some(job => job.name === 'PR / 規劃驗證'
        && job.steps?.some(step => step.name === name && step.conclusion === 'success'));
}

/** 查證相同 PR 版本的成功執行，回傳執行資訊或 null */
export async function reusableResult({github, context, now = Date.now, sleep = ms => new Promise(resolve => setTimeout(resolve, ms)),
    maxWaitMs = 40 * 60 * 1000}) {
    const client = api(github, context);
    const current = await client.run(context.runId);
    const pr = context.payload.pull_request;
    if (current.path !== workflowPath) throw new Error('非預期的驗證 workflow。');

    // 手動重跑一律走完整驗證
    if (current.run_attempt > 1) return null;

    // 等候同一 PR 的可查證驗證結果
    const deadline = now() + maxWaitMs;
    for (;;) {
        const runs = (await client.runs(current)).filter(run => samePullRequest(run, current, pr))
            .sort((a, b) => Date.parse(b.updated_at) - Date.parse(a.updated_at) || b.run_number - a.run_number);
        let pending = false;
        for (const listed of runs) {
            // 讀取該工作流程執行的最新嘗試
            const run = await client.run(listed.id);
            if (!samePullRequest(run, current, pr)) continue;
            if (run.status !== 'completed') {
                // 只等待較早的執行以避免互相等待
                if (run.run_number > current.run_number) continue;
                pending = true;
                break;
            }

            // 確認三個必要工作皆由完整驗證通過
            const jobs = await client.jobs(run);
            if (passedStep(jobs, '沿用有效結果') && !passedStep(jobs, '完整驗證')) continue;
            if (run.conclusion !== 'success' || !passedStep(jobs, '完整驗證')) return null;
            if (!requiredJobs.every(name => {
                const matches = jobs.filter(job => job.name === name);
                return matches.length === 1 && matches[0].status === 'completed' && matches[0].conclusion === 'success';
            })) return null;

            // 驗證相同版本與執行次數的證明仍有效
            const receipts = (await client.artifacts(run)).filter(artifact => artifact.name === receiptName(pr, run.run_attempt)
                && !artifact.expired && Date.parse(artifact.expires_at) > now()
                && Date.parse(artifact.created_at) <= now() && now() - Date.parse(artifact.created_at) < lifetime);
            if (receipts.length !== 1) return null;

            // 確認證明讀取期間的執行結果仍有效
            const latest = await client.run(run.id);
            if (latest.run_attempt !== run.run_attempt || latest.status !== 'completed' || latest.conclusion !== 'success') return null;
            return {runId: String(run.id), url: run.html_url, label: `#${run.run_number}（第 ${run.run_attempt} 次）`};
        }
        if (!pending || now() >= deadline) return null;
        await sleep(Math.min(30000, deadline - now()));
    }
}

/** 依 PR 事件與既有結果規劃完整驗證或沿用並輸出執行資訊 */
export async function planValidation({github, context, core, ...options}) {
    let source = null;
    if (metadataOnly(context.payload)) {
        try {
            source = await reusableResult({github, context, ...options});
        } catch (error) {
            core.warning(`無法查證既有結果，重新驗證：${error.message}`);
        }
    }

    // 輸出驗證方式與可沿用的證明來源
    const plan = {mode: source ? 'reuse' : 'full', sourceRun: source?.runId ?? '',
        sourceUrl: source?.url ?? '', sourceLabel: source?.label ?? ''};
    for (const [key, value] of Object.entries(plan)) core.setOutput(key, value);
    await core.summary.addHeading('驗證方式').addRaw(source
        ? `沿用已查證的 [${source.label}](${source.url})；來源與目標版本相同。`
        : '執行完整驗證；沒有可沿用的有效結果。').write();
    return plan;
}

/** 核對工作結果與 PR 版本並產生摘要，完整驗證通過時寫出證明 */
export async function finishValidation({github, context, core, env = process.env}) {
    // 核對 PR 來源與目標分支的實際版本
    const expected = context.payload.pull_request;
    const {data: current} = await github.rest.pulls.get({...context.repo, pull_number: expected.number});
    const {data: target} = await github.rest.git.getRef({...context.repo, ref: `heads/${current.base.ref}`});
    const fresh = current.state === 'open' && current.head.sha === expected.head.sha
        && current.base.ref === expected.base.ref && current.base.sha === expected.base.sha && target.object.sha === expected.base.sha;
    const passed = env.SUBMISSION_RESULT === 'success' && env.MERGE_RESULT === 'success';

    // 記錄各項檢查與版本狀態
    const labels = {success: '通過', failure: '失敗', cancelled: '已取消', skipped: '已跳過'};
    await core.summary.addHeading('檢查結果').addTable([
        [{data: '項目', header: true}, {data: '結果', header: true}],
        ['提交檢查', labels[env.SUBMISSION_RESULT] ?? '未知'],
        ['合併檢查', labels[env.MERGE_RESULT] ?? '未知'],
        ['檢查版本', fresh ? '最新' : '已過期，請同步目標分支後重跑'],
    ]).addDetails('版本', `PR: ${expected.head.sha}\n\n目標: ${expected.base.ref} / ${expected.base.sha}`).write();
    if (!fresh || !passed || !['full', 'reuse'].includes(env.VALIDATION_MODE)) {
        core.setFailed(fresh ? '檢查未通過，請查看失敗項目。' : '檢查版本已過期，請同步目標分支後重跑。');
        return;
    }

    // 複查沿用結果或簽發完整驗證證明
    if (env.VALIDATION_MODE === 'reuse') {
        const source = await reusableResult({github, context, maxWaitMs: 0});
        if (!source || source.runId !== env.SOURCE_RUN) {
            core.setFailed('沿用結果已失效，請選擇 Re-run all jobs 重新驗證。');
            return;
        }
        await core.summary.addRaw(`沿用已查證的 [${source.label}](${source.url})；未重新建置。`).write();
    } else {
        const receipt = {schema: 1, repository: context.repo, pr: expected.number, head: expected.head.sha,
            base: expected.base.sha, baseRef: expected.base.ref, runId: context.runId, attempt: Number(env.GITHUB_RUN_ATTEMPT)};
        fs.writeFileSync(path.join(env.RUNNER_TEMP, 'native-validation.json'), JSON.stringify(receipt, null, 2) + '\n');
        core.setOutput('receipt', receiptName(expected, receipt.attempt));
    }
}
