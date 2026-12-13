ViewSettings = {
    Cockpit = {
        [1] = { -- 玩家座位 1
            CameraViewAngleLimits = { 20.0, 140.0 }, -- 視野角度下限與上限
            CockpitLocalPoint = { 3.065, 0.585, 0.000000 },
            CameraAngleRestriction = { false, 90.0, 0.4 },
            CameraAngleLimits = { 200.0, -90.0, 90.0 }, -- 左右偏轉上限 向下及向上俯仰上限
            EyePoint = { 0.0000000, 0.000000, 0.000000 },
            ShoulderSize = 0.25,
            Allow360rotation = false,
            limits_6DOF = {
                x = { -0.05, 0.30 }, -- 前後位移範圍
                y = { -0.3, 0.1 }, -- 垂直位移範圍
                z = { -0.17, 0.17 }, -- 左右位移範圍
                roll = 90.000000,
            },
        },
    },

    Chase = {
        LocalPoint = { -8.0, 3.0, -4.0 }, -- 左右 上下 前後偏移
        AnglesDefault = { -60.000000, -30.000000 },
    },

    Arcade = {
        LocalPoint = { -20.000000, 5.000000, 0.000000 },
        AnglesDefault = { 0.000000, -8.000000 },
    },
}

-- 快速視角依玩家座位與預設編號索引
SnapViews = {
    [1] = { -- 玩家座位 1
        [1] = {
            viewAngle = 70.611748,
            hAngle = -1.240272,
            vAngle = 0.850250,
            x_trans = 0.164295,
            y_trans = -0.074373,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },

        [2] = {
            viewAngle = 32.704346,
            hAngle = 25.696522,
            vAngle = -34.778103,
            x_trans = 0.264295,
            y_trans = -0.064373,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },

        [3] = {
            viewAngle = 32.704346,
            hAngle = 0.000000,
            vAngle = -47.845268,
            x_trans = 0.264295,
            y_trans = -0.064373,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },

        [4] = {
            viewAngle = 36.106045,
            hAngle = -28.878576,
            vAngle = -36.780628,
            x_trans = 0.264295,
            y_trans = -0.064373,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },

        [5] = {
            viewAngle = 88.727844,
            hAngle = 128.508865,
            vAngle = 13.131046,
            x_trans = 0.264295,
            y_trans = -0.064373,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },

        [6] = {
            viewAngle = 41.928593,
            hAngle = 0.000000,
            vAngle = -4.630446,
            x_trans = 0.264295,
            y_trans = -0.064373,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },

        [7] = {
            viewAngle = 88.727844,
            hAngle = -128.508865,
            vAngle = 13.131046,
            x_trans = 0.264295,
            y_trans = -0.064373,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },

        [8] = {
            viewAngle = 88.727844,
            hAngle = 81.648369,
            vAngle = -9.500000,
            x_trans = 0.264295,
            y_trans = -0.064373,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },

        [9] = {
            viewAngle = 88.727844,
            hAngle = 0.000000,
            vAngle = 34.180634,
            x_trans = 0.264295,
            y_trans = -0.064373,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },

        [10] = {
            viewAngle = 88.727844,
            hAngle = -80.997551,
            vAngle = -9.500000,
            x_trans = 0.264295,
            y_trans = -0.064373,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },

        [11] = { -- 左側後視鏡
            viewAngle = 85.0,
            hAngle = 18.0,
            vAngle = 3.3,
            x_trans = 0.2,
            y_trans = 0.1,
            z_trans = 0.0,
            rollAngle = 0.0,
        },

        [12] = { -- 右側後視鏡
            viewAngle = 85.0,
            hAngle = -18.0,
            vAngle = 3.3,
            x_trans = 0.2,
            y_trans = 0.1,
            z_trans = 0.0,
            rollAngle = 0.0,
        },

        [13] = { -- 預設視角
            viewAngle = 75.000000,
            hAngle = 0.000000,
            vAngle = -13.000000,
            x_trans = 0,
            y_trans = -0.0106,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },

        [14] = { -- VR 頭戴顯示器視角
            viewAngle = 75.000000,
            hAngle = 0.000000,
            vAngle = -13.000000,
            x_trans = 0.05,
            y_trans = -0.0106,
            z_trans = 0.000000,
            rollAngle = 0.000000,
        },
    },
}
