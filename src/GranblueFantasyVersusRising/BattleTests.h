// Checks for BattleInterpolation.h. Included by tests.cpp, never by the fix.
namespace BattleTests
{
    using namespace DirectX;
    using namespace Battle;

    static bool Near(float a, float b, float slack = 0.001f) { return fabsf(a - b) <= slack; }

    static XMFLOAT4X4 Matrix(float degrees, float x, float y, float z, float size = 1)
    {
        XMFLOAT4X4 out;
        XMStoreFloat4x4(&out, XMMatrixScaling(size, size, size) * XMMatrixRotationZ(XMConvertToRadians(degrees)) * XMMatrixTranslation(x, y, z));
        return out;
    }

    static XMFLOAT3 Put(XMFLOAT3 at, const XMFLOAT4X4& matrix)
    {
        XMStoreFloat3(&at, XMVector3Transform(XMLoadFloat3(&at), XMLoadFloat4x4(&matrix)));
        return at;
    }

    static void Steps()
    {
        // Ten seconds hold 600 steps at any frame rate from 60 up, never two in one frame.
        for (double rate : { 60.0, 75.0, 120.0, 144.0, 165.0, 240.0, 500.0 })
        {
            Clock test = {};
            int steps = 0;
            for (int i = 1; i <= (int)(rate * 10); ++i)
            {
                steps += test.Advance(100 + i / rate);
                assert(test.Fraction() >= 0 && test.Fraction() <= 1);
            }
            assert(abs(steps - 600) <= 1);
        }

        // A short hitch is made up one step a frame. A long stop isn't made up.
        Clock test = {};
        test.Advance(1);
        assert(test.Advance(1.1) && test.Fraction() == 1);
        int caught = 0;
        for (int i = 1; i <= 20; ++i) caught += test.Advance(1.1 + i * 0.001);
        assert(caught == 6);
        assert(test.Advance(9) && test.Fraction() == 0 && !test.Advance(9.001));

        // Frames that start in uneven pairs still show evenly spaced moments, near the real time.
        test = {};
        double now = 50, last = 0;
        int steps = 0;
        for (int i = 0; i < 1440; ++i)
        {
            now += i % 2 ? 0.003 : 0.011;
            steps += test.Advance(now);
            if (i > 200) assert(fabs(test.moment - last - 0.007) < 0.0005 && fabs(test.moment - now) < 0.005);
            last = test.moment;
        }
        assert(abs(steps - 605) <= 2);
        // One slow frame doesn't change the pace of the ones after it, and time never runs backwards.
        for (double slow : { 0.02, 0.05, 0.15 })
        {
            test.Advance(now += slow);
            for (int i = 0; i < 100; ++i)
            {
                last = test.moment;
                test.Advance(now += 0.007);
                assert(test.moment >= last && test.moment - last < 0.0085);
            }
            assert(fabs(test.moment - now) < 0.002);
        }
    }

    static double shownAt;
    static int shownWith;
    static char Show(BYTE*, unsigned interval)
    {
        shownAt = Seconds();
        shownWith = (int)interval;
        return 1;
    }

    static void Pictures()
    {
        // Every other picture is ready 4 ms sooner. All are shown equally late.
        Pace test = {};
        double last = 0;
        for (int i = 0; i < 200; ++i)
        {
            double start = 10 + i * 0.007, ready = start + (i % 2 ? 0.002 : 0.006), shown = test.Moment(start, ready);
            assert(shown >= ready && shown - start <= StepTime);
            if (i > 1) assert(fabs(shown - last - 0.007) < 0.0001);
            last = shown;
        }
        // A very late one doesn't hold the rest back for more than a step, or for long.
        assert(test.Moment(20, 20.5) == 20.5 && fabs(test.late - StepTime) < 1e-9);
        for (int i = 1; i <= 300; ++i) last = test.Moment(20 + i * 0.007, 20 + i * 0.007 + 0.002) - 20 - i * 0.007;
        assert(last < 0.003);

        present = Show;
        active = true;
        vsync = 0;
        pace = {};
        shown = begun = 0;
        auto show = [&](double late, double start)
        {
            pace.late = late;
            moments[begun++ % 8] = start;
            PresentHook(nullptr, 1);
            return shownAt - start;
        };
        double held = show(0.012, Seconds());
        assert(held >= 0.0118 && held < 0.03 && shownWith == 0 && shown == 1);
        // Nothing to wait for: no start known, VSync does the pacing, or no fight.
        double before = Seconds();
        pace.late = 0.012;
        PresentHook(nullptr, 1);
        assert(shownAt - before < 0.005 && shown == 1);
        vsync = 1;
        assert(show(0.012, Seconds()) < 0.005 && shownWith == 1);
        vsync = 0;
        active = false;
        assert(show(0.012, Seconds()) < 0.005);
        active = true;
        // Pictures that were never shown are skipped.
        for (int i = 0; i < 6; ++i) moments[begun++ % 8] = 1;
        assert(show(0.012, Seconds()) >= 0.0118 && shown == begun);

        active = false;
        vsync = -1;
        PresentHook(nullptr, 1);
        assert(shownWith == 1);
        present = nullptr;
        pace = {};
    }

    static void Turns()
    {
        XMFLOAT4X4 out = Matrix(0, 1, 2, 3);
        assert(Turn(Matrix(0, 0, 0, 0), Matrix(60, 0, 0, 0, 3), 0.5f, 0, out));
        XMFLOAT4X4 half = Matrix(30, 1, 2, 3, 2);
        for (int i = 0; i < 16; ++i) assert(Near((&out.m[0][0])[i], (&half.m[0][0])[i]));

        // The first row has turned a little and the other two have flipped over. None may be written.
        XMFLOAT4X4 flipped = Matrix(30, 0, 0, 0);
        for (int i = 0; i < 3; ++i)
        {
            flipped.m[1][i] *= -1;
            flipped.m[2][i] *= -1;
        }
        out = flipped;
        assert(!Turn(Matrix(0, 0, 0, 0), flipped, 0.5f, 0, out) && !memcmp(&out, &flipped, sizeof(out)));
        assert(!Turn(Matrix(0, 0, 0, 0, 0), flipped, 0.5f, 0, out) && !memcmp(&out, &flipped, sizeof(out)));

        // Mirrored fighters turn the same way.
        XMFLOAT4X4 a = Matrix(10, 0, 0, 0), b = Matrix(50, 0, 0, 0), middle = Matrix(30, 0, 0, 0);
        for (XMFLOAT4X4* m : { &a, &b, &middle }) for (int i = 0; i < 3; ++i) m->m[1][i] *= -1;
        out = b;
        assert(Turn(a, b, 0.5f, 0, out));
        for (int i = 0; i < 12; ++i) assert(Near((&out.m[0][0])[i], (&middle.m[0][0])[i]));
    }

    static void Parts()
    {
        Track track;
        track.Sample(Matrix(0, 10, 0, 0), 1);
        assert(!track.moving);
        track.Sample(Matrix(40, 30, 0, 0), 2);
        XMFLOAT4X4 out = track.current, half = Matrix(20, 20, 0, 0);
        track.Blend(0.5f, out);
        for (int i = 0; i < 16; ++i) assert(Near((&out.m[0][0])[i], (&half.m[0][0])[i]));

        // A second submission in the same step keeps the step before.
        track.Sample(Matrix(40, 50, 0, 0), 2);
        out = track.current;
        track.Blend(0.5f, out);
        assert(Near(out._41, 30));
        track.Settle();
        out = track.current;
        track.Blend(0.25f, out);
        assert(out._41 == 50);

        // Moved to another place, turned round, or switched off by scale: straight there.
        const XMFLOAT4X4 jumps[] = { Matrix(40, 500, 0, 0), Matrix(220, 500, 0, 0), Matrix(220, 500, 0, 0, 0) };
        for (int i = 0; i < 3; ++i)
        {
            track.Sample(jumps[i], 3 + i);
            out = track.current;
            track.Blend(0.25f, out);
            assert(!track.moving && !memcmp(&out, &jumps[i], sizeof(out)));
        }
    }

    static void Bones()
    {
        // 0 is a root, 1 a finger modelled far from the root, 2 is never drawn, 3 starts out not drawn.
        BYTE meshA, meshB;
        const XMFLOAT3 finger{ 60, -3, 126 };
        XMFLOAT4X4 binds[4] = { Matrix(0, 0, 0, 0), Matrix(0, -60, 3, -126), Matrix(0, 0, 0, 0), Matrix(0, 0, 0, 0) };
        unsigned short first[] = { 0, 1 }, all[] = { 0, 1, 3 }, spare[] = { 1 };
        BoneList some{ first, 2, 2 }, more{ all, 3, 3 }, extra{ spare, 1, 1 };
        auto posed = [&](float degrees, float x)
        {
            XMFLOAT4X4 out;
            XMStoreFloat4x4(&out, XMMatrixTranslation(-60, 3, -126) * XMMatrixRotationX(XMConvertToRadians(degrees)) * XMMatrixTranslation(x, 20, 130));
            return out;
        };

        float nothing = std::numeric_limits<float>::quiet_NaN();
        XMFLOAT4X4 lost;
        for (int i = 0; i < 16; ++i) (&lost.m[0][0])[i] = nothing;

        Pose pose;
        XMFLOAT4X4 now[4] = { Matrix(0, 0, 0, 0), posed(0, 30), lost, lost }, out[4];
        pose.Sample(now, 4, &meshA, binds, &some, &extra, 1);
        assert(pose.moved.empty());

        // Turned by more than a quarter: the finger keeps its new turn and still follows the hand.
        for (float degrees : { 40.0f, 110.0f, 135.0f, 180.0f })
        {
            Pose test = pose;
            now[1] = posed(degrees, 50);
            now[3] = Matrix(0, 5, 0, 0);
            test.Sample(now, 4, &meshA, binds, &more, &extra, 2);
            assert(test.moved.size() == 1 && test.moved[0] == 1);
            memcpy(out, now, sizeof(out));
            test.Blend(0.25f, out);
            XMFLOAT3 at = Put(finger, out[1]);
            assert(Near(at.x, 35, 0.01f) && Near(at.y, 20, 0.01f) && Near(at.z, 130, 0.01f));
            XMFLOAT3 tip = Put({ 62, -3, 126 }, out[1]);
            assert(Near(tip.x, 37, 0.1f) && Near(tip.y, 20, 0.1f) && Near(tip.z, 130, 0.1f));
            assert(!memcmp(&out[2], &lost, sizeof(lost)) && !memcmp(&out[3], &now[3], sizeof(lost)));
        }

        // Hair blown up to many times its size and spun in one step has no middle. Spinning or growing alone does.
        {
            auto sized = [&](float degrees, float size)
            {
                XMVECTOR place = XMMatrixInverse(nullptr, XMLoadFloat4x4(&binds[1])).r[3];
                XMFLOAT4X4 out;
                XMStoreFloat4x4(&out, XMMatrixTranslationFromVector(XMVectorNegate(place)) * XMMatrixScaling(size, size, size) *
                    XMMatrixRotationX(XMConvertToRadians(degrees)) * XMMatrixTranslationFromVector(place));
                return out;
            };
            const struct { float fromTurn, fromSize, turn, size; bool torn; } changes[] = {
                { 0, 1, 180, 1, false }, { 0, 1, 20, 12, false }, { 0, 1, 100, 1.8f, false }, { 0, 113.5f, 122, 11.5f, true }, { 0, 1, 70, 107, true }, { 0, 6.9f, 100, 6.4f, true },
                { 0, 5, 75, 5, false }, { 0, 5, 85, 6, false }
            };
            for (const auto& c : changes)
            {
                Pose hair;
                now[1] = sized(c.fromTurn, c.fromSize);
                hair.Sample(now, 4, &meshA, binds, &some, nullptr, 1);
                assert(!hair.Torn());
                now[1] = sized(c.turn, c.size);
                hair.Sample(now, 4, &meshA, binds, &some, nullptr, 2);
                assert(hair.moved.size() == 1 && hair.Torn() == c.torn);
            }
        }

        // Moved right across the stage, or on another mesh.
        now[1] = posed(0, 500);
        pose.Sample(now, 4, &meshA, binds, &some, nullptr, 2);
        memcpy(out, now, sizeof(out));
        pose.Blend(0.25f, out);
        assert(!memcmp(out + 1, now + 1, sizeof(lost)));

        // An arrow turned round and put elsewhere: one end moves 305 and the other 255. Both jump.
        {
            BYTE bow;
            XMFLOAT4X4 straight[4] = { Matrix(0, 0, 0, 0), Matrix(0, 0, 0, 0), Matrix(0, 0, 0, 0), Matrix(0, 0, 0, 0) };
            XMFLOAT4X4 parts[4] = { straight[0], straight[0], straight[0], straight[0] };
            unsigned short every[] = { 0, 1, 2, 3 };
            BoneList whole{ every, 4, 4 };
            Pose arrow;
            arrow.Sample(parts, 4, &bow, straight, &whole, nullptr, 1);
            parts[0] = Matrix(0, 40, 0, 0);
            parts[1] = Matrix(0, 305, 0, 0);
            parts[2] = Matrix(0, 255, 10, 0);
            parts[3] = Matrix(0, 0, 0, 190);
            arrow.Sample(parts, 4, &bow, straight, &whole, nullptr, 2);
            assert(arrow.moved.size() == 2 && arrow.moved[0] == 0 && arrow.moved[1] == 3);

            // The same arrow moving a little less is blended whole.
            parts[1] = Matrix(0, 305 + 260, 0, 0);
            parts[2] = Matrix(0, 255 + 210, 10, 0);
            arrow.Sample(parts, 4, &bow, straight, &whole, nullptr, 3);
            assert(arrow.moved.size() == 2 && arrow.moved[0] == 1 && arrow.moved[1] == 2);
        }
        now[1] = posed(0, 520);
        pose.Sample(now, 4, &meshB, binds, &some, nullptr, 3);
        assert(pose.moved.empty());
        now[1] = posed(0, 540);
        pose.Sample(now, 4, &meshB, binds, &some, nullptr, 4);
        assert(pose.moved.size() == 1);
        pose.Settle();
        assert(pose.moved.empty());
    }

    static void Particles()
    {
        constexpr int stride = 128;
        BYTE emitter;
        auto particle = [](float* p, float age, float rate, float x, float roll, float size)
        {
            memset(p, 0, stride);
            p[Cloud::Age] = age;
            p[Cloud::LifeRate] = rate;
            p[Cloud::Place] = p[Cloud::LastPlace] = x;
            p[Cloud::Roll] = roll;
            p[Cloud::Size] = size;
        };

        float then[4 * 32], now[4 * 32], shown[4 * 32];
        particle(then, 0.1f, 2, 10, 3, 4);
        particle(then + 32, 0.9f, 2, 10, 0, 4);
        particle(then + 64, 0.1f, 2, 10, 0, 4);
        particle(then + 96, 0.1f, 2, 10, 0, 4);
        particle(now, 0.1f + 2 / 60.0f, 2, 20, 3 + 0.4f - XM_2PI, 6);
        particle(now + 32, 0.0f, 2, 900, 0, 8);
        particle(now + 64, 0.1f + 2 / 60.0f, 3, 30, 0, 8);
        particle(now + 96, 0.1f + 2 / 60.0f, 2, 900, 0, 8);

        Cloud cloud{ &emitter };
        unsigned short alive[] = { 0, 1, 2, 3 };
        cloud.Sample((BYTE*)then, sizeof(then), stride, 1);
        cloud.Sample((BYTE*)now, sizeof(now), stride, 2);
        memcpy(shown, now, sizeof(now));
        assert(cloud.Blend((BYTE*)shown, alive, 4, 0, 0, 0.5f));
        assert(Near(shown[Cloud::Place], 15) && Near(shown[Cloud::Roll], 3.2f) && Near(shown[Cloud::Size], 5) && Near(shown[Cloud::Age], 0.1f + 1 / 60.0f));
        // A new particle in an old slot, one with another lifetime and one that jumped are left alone.
        assert(!memcmp(shown + 32, now + 32, 3 * stride));

        Effect effect;
        effect.Of(&emitter).Sample((BYTE*)then, sizeof(then), stride, 1);
        effect.Of(&emitter).Sample((BYTE*)now, sizeof(now), stride, 2);
        effect.Settle();
        assert(effect.clouds.size() == 1 && !effect.clouds[0].Blend((BYTE*)shown, alive, 4, 0, 0, 0.5f));
    }

    static BYTE packet[0x180];
    static BYTE* Packet(BYTE*, bool) { return packet; }

    static void GpuParticles()
    {
        BYTE component[8], emitter[64] = {};
        *(BYTE**)(emitter + EmitterPart) = component;
        Effect effect;
        GpuTimes& times = *(GpuTimes*)(packet + GpuTimesInPacket);
        const float length = 1 / 60.0f;
        gpuPacket = Packet;
        part = 0.25f;

        // The step itself is sent whole. The picture is wound back by the rest of it.
        sending = { component, nullptr, nullptr, &effect, false };
        times = { length, 1, length * 2, 0, length };
        GpuPacketHook(emitter, false);
        assert(times.length == length && times.times == 1 && times.elapsed == length);
        assert(times.shownTimes == 1 && Near(times.shownLength, -length * 0.75f) && effect.moving);

        // Sent again with no time passed.
        sending.again = true;
        part = 1;
        times = { 0, 1, length * 2, 0, 0 };
        GpuPacketHook(emitter, false);
        assert(times.length == 0 && times.elapsed == 0 && times.shownTimes == 1 && Near(times.shownLength, 0));

        // Warm-up, several passes at once and the emitter's own display pass keep the game's numbers.
        sending.again = false;
        const GpuTimes left[] = { { 0.2f, 1, 0, 0, 0.2f }, { length, 3, 0, 0, length * 3 }, { length, 1, 0.01f, 1, length }, { 0, 1, 0, 0, 0 } };
        for (GpuTimes stock : left)
        {
            times = stock;
            GpuPacketHook(emitter, false);
            assert(!memcmp(&times, &stock, sizeof(times)));
        }

        // Another component's emitter.
        BYTE other[64] = {};
        times = { length, 1, 0, 0, length };
        GpuPacketHook(other, false);
        assert(times.shownTimes == 0);
        sending = {};
    }

    static void HelpLines()
    {
        BYTE list[64] = {}, *end = list + 12;
        void* first = list;
        CRITICAL_SECTION guard;
        InitializeCriticalSection(&guard);
        memcpy(list, "Reset  Stand", 12);
        TextList test{ list, &end, &first, &guard };
        test.Keep();
        test.PutBack();
        assert(end == list + 12);

        // Drawn and thrown away.
        end = list;
        first = nullptr;
        memset(list, 0, sizeof(list));
        test.PutBack();
        assert(end == list + 12 && first == list && !memcmp(list, "Reset  Stand", 12));

        // Nothing listed in the last step.
        end = list;
        first = nullptr;
        test.Keep();
        test.PutBack();
        assert(end == list && !first);
        DeleteCriticalSection(&guard);
    }

    static void Camera()
    {
        BYTE player, other;
        active = true;
        step = 1;
        part = 0.25f;
        viewPlayer = nullptr;
        cutStep = -1;
        View view{ { 0, 0, 100 }, { 0, 356, 0 }, 50 }, shown = view;
        BlendView(&player, (BYTE*)&shown);
        assert(!memcmp(&shown, &view, sizeof(view)));

        step = 2;
        view = { { 8, 0, 100 }, { 0, 4, 0 }, 54 };
        shown = view;
        BlendView(&player, (BYTE*)&shown);
        assert(Near(shown.place[0], 2) && Near(remainderf(shown.turn[1] - 358, 360), 0) && Near(shown.angle, 51));
        shown = view;
        BlendView(&other, (BYTE*)&shown);
        assert(!memcmp(&shown, &view, sizeof(view)));
        shown = view;
        part = 0.75f;
        BlendView(&player, (BYTE*)&shown);
        assert(Near(shown.place[0], 6));

        // A change of shot: nothing in that step is blended.
        const View shots[] = {
            { { 8, 206, 100 }, { 0, 4, 0 }, 54 }, { { 8, 206, 100 }, { 0, 21.4f, 0 }, 54 }, { { 8, 287, 100 }, { 0, 28.9f, 0 }, 60 }
        };
        for (const View& shot : shots)
        {
            ++step;
            part = 0.25f;
            shown = shot;
            BlendView(&player, (BYTE*)&shown);
            assert(!memcmp(&shown, &shot, sizeof(shot)) && cutStep == step && part == 1);
        }

        // The quickest move seen in a super still counts as movement.
        ++step;
        part = 0.25f;
        shown = { { 8, 408, 100 }, { 0, 33.9f, 0 }, 62.6f };
        BlendView(&player, (BYTE*)&shown);
        assert(cutStep != step && Near(shown.place[1], 317.25f));
        active = false;
        shown = {};
        BlendView(&player, (BYTE*)&shown);
        assert(shown.place[1] == 0);
        viewPlayer = nullptr;
        part = 1;
    }

    static BYTE sceneViewData[0x2000];
    static BYTE* View(void*, void*, void*, void*, void*, void*, int) { return sceneViewData; }

    static void Scenery()
    {
        BYTE player;
        StageClocks own = {};
        StageClocks*& used = *(StageClocks**)(sceneViewData + (clocksInView = 0x16C8));
        sceneView = View;
        active = true;
        viewPlayer = &player;
        clockStep = -1;
        step = 5;
        part = 0.5f;
        own.game = 1;
        own.stage = 10;
        used = &own;
        SceneViewHook(&player, nullptr, nullptr, nullptr, nullptr, nullptr, 0);
        assert(used != &own && used->stage == 10);
        step = 6;
        own.game = 1.5f;
        own.stage = 11;
        used = &own;
        SceneViewHook(&player, nullptr, nullptr, nullptr, nullptr, nullptr, 0);
        assert(used != &own && used->stage == 10.5f && used->lastStage == 10 && used->game == 1.25f && own.stage == 11);

        // Started again from nothing.
        step = 7;
        own.game = own.stage = 0;
        used = &own;
        SceneViewHook(&player, nullptr, nullptr, nullptr, nullptr, nullptr, 0);
        assert(used->stage == 0 && used->lastStage == 0);
        active = false;
        used = &own;
        SceneViewHook(&player, nullptr, nullptr, nullptr, nullptr, nullptr, 0);
        assert(used == &own);
        viewPlayer = nullptr;
        part = 1;
    }

    static float givenTimes[3];
    static BYTE* Family(BYTE* family, BYTE* values)
    {
        memcpy(givenTimes, values + 0x44, sizeof(givenTimes));
        return family;
    }

    static void PictureTimes()
    {
        BYTE values[0x60] = {}, own[8], other[8];
        float* times = (float*)(values + 0x44);
        auto draw = [&](BYTE* drawn)
        {
            *(BYTE**)(values + 8) = drawn;
            times[0] = 500;
            times[1] = 0.007f;
            times[2] = 600;
            ViewFamilyHook(nullptr, values);
            // The game's own copy is left as it was.
            assert(times[0] == 500 && times[1] == 0.007f && times[2] == 600);
        };
        auto untouched = [] { return givenTimes[0] == 500 && givenTimes[1] == 0.007f && givenTimes[2] == 600; };

        viewFamily = Family;
        scene = own;
        gameThread = GetCurrentThreadId();
        active = true;
        timeBefore[0] = 10;
        timeNow[0] = 10.5f;
        timeBefore[1] = 20;
        timeNow[1] = 21;
        shownTime = 10;
        part = 0.25f;
        draw(own);
        assert(Near(givenTimes[0], 10.125f) && Near(givenTimes[1], 0.125f) && Near(givenTimes[2], 20.25f));
        part = 0.75f;
        draw(own);
        assert(Near(givenTimes[0], 10.375f) && Near(givenTimes[1], 0.25f) && Near(givenTimes[2], 20.75f));

        draw(other);
        assert(untouched());
        stepping = true;
        draw(own);
        assert(untouched());
        stepping = false;

        // Menus and the HUD are drawn on another thread and name the same scene. They keep their own time.
        std::thread(draw, own).join();
        assert(untouched() && Near(shownTime, 10.375f));
        active = false;
        draw(own);
        assert(untouched());
        viewFamily = nullptr;
        scene = nullptr;
        part = 1;
    }

    static BYTE part1[2048], part2[2048];
    static int sent;
    static float sentAt;
    static void TakeTransform(BYTE*, BYTE* component)
    {
        ++sent;
        XMFLOAT4X4 out;
        RenderMatrixHook(component, &out);
        sentAt = out._41;
    }
    static XMFLOAT4X4* GameMatrix(BYTE*, XMFLOAT4X4* out) { return &(*out = Matrix(0, 20, 0, 0)); }

    // Turned off in the middle of a move, the part is drawn once more where the fight has it. When the
    // fight is gone its parts are gone too, and nothing may be sent.
    static void Stopping()
    {
        renderMatrix = GameMatrix;
        updateTransform = TakeTransform;
        *(BYTE**)(part1 + PartProxy) = part1;
        for (int gone = 0; gone <= 1; ++gone)
        {
            Start(::world, 120, 0);
            step = 2;
            part = 0.5f;
            Track& track = tracks[part1];
            track.Sample(Matrix(0, 10, 0, 0), 1);
            track.Sample(Matrix(0, 20, 0, 0), 2);
            tracks[part2] = track;
            tracks[part2].removed = true;
            sent = 0;
            Send(part1, track);
            assert(sent == 1 && Near(sentAt, 15));
            Stop("test", !gone);
            assert(sent == (gone ? 1 : 2) && Near(sentAt, gone ? 15.0f : 20.0f));
            assert(!active && tracks.empty() && vsync == -1 && !Battle::world && !scene && part == 1);
        }
        updateTransform = nullptr;
        renderMatrix = nullptr;
    }

    static void Settings()
    {
        assert(RateSetting("Unlimited") == 0 && RateSetting("unlimited") == 0);
        assert(RateSetting("61") == 61 && RateSetting("120") == 120 && RateSetting("500") == 500);
        for (const char* value : { "", "0", "60", "501", "-1", "120.5", "120fps", "9999", " 120" }) assert(RateSetting(value) == -1);
    }

    // Only the local modes, and never Training entered from a lobby.
    static void Modes()
    {
        BYTE instance[0x1000] = {};
        *(BYTE**)(::world + WorldGameInstance) = instance;
        TrainingFromLobby = 0x9D1;
        const float rate = 120;
        request = (int)rate;
        installed = true;
        for (mode = 0; mode <= 28; ++mode)
        {
            for (int net = 0; net <= 1; ++net)
            {
                for (int lobby = 0; lobby <= 1; ++lobby)
                {
                    state[NetworkFlags] = (BYTE)net;
                    instance[TrainingFromLobby] = (BYTE)lobby;
                    bool local = WalkArea::Offline(mode, net != 0) && !(mode == 6 && lobby);
                    assert(LocalFight(::world) == local);
                    assert(FrameLimit(::world, true) == (local ? 120 : -1) && active == local);
                    assert(FrameLimit(::world, false) == -1 && !active);
                }
            }
        }
        *(BYTE**)(::world + WorldGameInstance) = nullptr;
        mode = 6;
        state[NetworkFlags] = 0;
        assert(!LocalFight(::world));

        // Turned off, or another world, during a fight.
        *(BYTE**)(::world + WorldGameInstance) = instance;
        instance[TrainingFromLobby] = 0;
        assert(FrameLimit(::world, true) == 120 && active);
        request = -1;
        assert(FrameLimit(::world, true) == -1 && !active);
        request = 0;
        assert(FrameLimit(::world, true) == 0 && active && FrameLimit(nullptr, true) == -1 && !active);
        *(BYTE**)(::world + WorldGameState) = nullptr;
        assert(FrameLimit(::world, true) == -1);
        *(BYTE**)(::world + WorldGameState) = state;

        // A new fight can be put at the old one's address.
        BYTE oldScene, newScene;
        *(BYTE**)(::world + WorldScene) = &oldScene;
        assert(FrameLimit(::world, true) == 0 && scene == &oldScene);
        step = 50;
        *(BYTE**)(::world + WorldScene) = &newScene;
        assert(FrameLimit(::world, true) == 0 && scene == &newScene && step == 0);
        *(BYTE**)(::world + WorldScene) = nullptr;
        installed = false;
        assert(FrameLimit(::world, true) == -1);
        request = -1;
    }

    static double given, told;
    static int ticks;
    static void CountTick(BYTE*, int, float elapsed)
    {
        ++ticks;
        given = elapsed;
        told = *frameTime;
        assert(stepping);
        if (!*text.first) *text.end = text.start + 6, *text.first = text.start;
    }

    // The fight is given a sixtieth of a second each time, however fast frames go by.
    static void WorldTicks()
    {
        BYTE list[64] = "Reset", *end = list + 6;
        void* first = list;
        CRITICAL_SECTION guard;
        InitializeCriticalSection(&guard);
        TextList own = text;
        text = { list, &end, &first, &guard };
        double frame = 0.005;
        frameTime = &frame;
        worldTick = CountTick;
        Battle::world = ::world;
        active = true;
        Battle::clock = {};
        step = ticks = 0;
        cutStep = -1;

        LARGE_INTEGER frequency, start, now;
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&start);
        double seconds = 0, longest = 0;
        int frames = 0, blended = 0;
        for (; seconds < 0.5; ++frames)
        {
            int before = ticks;
            WorldTickHook(::world, 2, 0.005f);
            assert(frame == 0.005 && !stepping && ticks <= before + 1 && stepped == (ticks != before));
            assert(end == list + 6 && first == list);
            blended += part > 0.1f && part < 0.9f;
            // Drawn, then thrown away.
            end = list;
            first = nullptr;
            Sleep(1);
            QueryPerformanceCounter(&now);
            double last = seconds;
            seconds = (double)(now.QuadPart - start.QuadPart) / frequency.QuadPart;
            longest = max(longest, seconds - last);
        }
        assert(ticks == step && ticks <= (int)(seconds * 60) + 2);
        // Steps are dropped on purpose when the PC stalls, so they are only counted in a clean run.
        if (longest < 1 / 60.0) assert(ticks >= (int)(seconds * 60) - 2 && frames > ticks && blended > ticks / 2);
        else printf("World step count skipped: the PC stalled for %.0f ms\n", longest * 1000);
        assert(fabs(given - 1 / 60.0) < 1e-6 && fabs(told - 1 / 60.0) < 1e-9);

        // Another world is none of its business.
        BYTE other[8];
        stepping = true;
        int before = ticks;
        WorldTickHook(other, 2, 0.005f);
        assert(ticks == before + 1 && fabs(given - 0.005) < 1e-6 && step == ticks - 1);
        stepping = active = unsent = false;
        Battle::world = nullptr;
        worldTick = nullptr;
        text = own;
        part = 1;
        DeleteCriticalSection(&guard);
    }

    static void All()
    {
        Steps();
        Pictures();
        Turns();
        Parts();
        Bones();
        Particles();
        GpuParticles();
        HelpLines();
        Camera();
        Scenery();
        PictureTimes();
        WorldTicks();
        Stopping();
        Settings();
        Modes();
    }
}
