// 提交訊息與 PR 標題格式為 <type>(<scope>): <title>

module.exports = {
    extends: ["@commitlint/config-conventional"],
    rules: {
        // 提交類型採固定清單
        "type-enum": [
            2, // error
            "always",
            ["feat", "fix", "refactor", "docs", "chore"],
        ],

        // 提交範圍對應專案模組
        "scope-empty": [2, "never"],
        "scope-enum": [
            2, // error
            "always",
            ["core", "efm", "cockpit", "assets", "tooling", "docs"],
        ],

        // 類型與範圍使用小寫，標題可使用中文
        "type-case": [2, "always", "lower-case"],
        "scope-case": [2, "always", "lower-case"],
        "subject-case": [0],

        // 標題超出長度時顯示警告
        "header-max-length": [1, "always", 100],

        "body-max-line-length": [0],
        "footer-max-line-length": [0],
    },
};
