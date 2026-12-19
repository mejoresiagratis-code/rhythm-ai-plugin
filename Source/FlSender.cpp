#include "FlSender.h"
#include "FlKeys.h"
#include "Text.h"

juce::File FlSender::scriptFile() { return FlProject::pyscriptFolder().getChildFile ("Rhythm AI enviar.pyscript"); }

juce::String FlSender::firstTimeHint()
{
    return U ("Primera vez en esta sesión de FL: en el piano roll que se ha abierto, menú Scripts > Rhythm AI > "
              "\"Rhythm AI enviar\". Solo una vez: después Rhythm AI lo hace solo. Esperando...");
}

namespace
{
    juce::File ackFile() { return FlProject::pyscriptFolder().getChildFile ("rai_hecho.txt"); }
    juce::File backupFor (int channel) { return FlProject::pyscriptFolder().getChildFile ("rai_antes_canal" + juce::String (channel + 1) + ".json"); }
}

void FlSender::command (const juce::String& c, std::function<void (const FlLink::Reply&)> cb, int timeoutMs)
{
    fl.link().send (c, std::move (cb), timeoutMs);
}

void FlSender::runAll (std::shared_ptr<juce::StringArray> commands, int i, std::shared_ptr<juce::StringArray> replies, Next next)
{
    if (i >= commands->size()) { next (true, {}); return; }
    juce::WeakReference<FlSender> weak (this);
    command ((*commands)[i], [weak, commands, i, replies, next] (const FlLink::Reply& r)
    {
        auto* self = weak.get();
        if (self == nullptr) return;
        if (! r.ok) { next (false, r.timeout ? U ("FL no ha respondido a tiempo") : r.text); return; }
        if (replies != nullptr) replies->add (r.text);
        self->runAll (commands, i + 1, replies, next);
    });
}

void FlSender::runScript (int channel, const juce::String& script, Next next)
{
    const int mySeq = ++seq;
    const auto folder = FlProject::pyscriptFolder();
    folder.createDirectory();
    ackFile().deleteFile();
    // El número del envío va dentro del script: el acuse dice qué envío se ejecutó.
    if (! scriptFile().replaceWithText (script.replace ("ENVIO = 0\n", "ENVIO = " + juce::String (mySeq) + "\n")))
    {
        next (false, U ("no puedo escribir el script en ") + folder.getFullPathName());
        return;
    }
    juce::WeakReference<FlSender> weak (this);
    const auto c = juce::String (channel);
    // widPianoRoll = 3: abre el piano roll del canal elegido y lo pone delante.
    command ("multi call channels.selectOneChannel " + c + " | call ui.showWindow 3 | call ui.setFocused 3",
             [weak, mySeq, next] (const FlLink::Reply& r)
    {
        if (weak.get() == nullptr) return;
        if (! r.ok) { next (false, r.text); return; }
        juce::Timer::callAfterDelay (500, [weak, mySeq, next]
        {
            auto* self = weak.get();
            if (self == nullptr) return;
            std::string info;
            flSendCtrlAltY (true, info);
            self->waitAck (mySeq, juce::Time::getMillisecondCounterHiRes(), false, next);
        });
    });
}

void FlSender::waitAck (int mySeq, double start, bool hinted, Next next)
{
    if (ackFile().loadFileAsString().trim().getIntValue() == mySeq) { next (true, {}); return; }
    const double waited = juce::Time::getMillisecondCounterHiRes() - start;
    if (waited > 120000.0) { next (false, U ("el piano roll no ejecutó el script (2 minutos esperando)")); return; }
    if (! hinted && waited > 5000.0) { progress (firstTimeHint()); hinted = true; }
    juce::WeakReference<FlSender> weak (this);
    juce::Timer::callAfterDelay (250, [weak, mySeq, start, hinted, next]
    {
        if (auto* self = weak.get()) self->waitAck (mySeq, start, hinted, next);
    });
}

void FlSender::send (std::vector<Job> jobs, bool copyPattern, Done done)
{
    if (running) { done (false, U ("Ya hay un envío en marcha.")); return; }
    jobs.erase (std::remove_if (jobs.begin(), jobs.end(), [] (const Job& j) { return j.channel < 0 || j.clip.notes.empty(); }), jobs.end());
    if (jobs.empty()) { done (false, U ("No hay nada que enviar: elige un canal de FL para alguna pista.")); return; }
    // Varias pistas o piezas al mismo canal: se juntan (si no, la segunda borraría la primera).
    std::vector<Job> merged;
    for (auto& j : jobs)
    {
        auto it = std::find_if (merged.begin(), merged.end(), [&j] (const Job& m) { return m.channel == j.channel; });
        if (it == merged.end()) { merged.push_back (j); continue; }
        it->clip.track << "+" << j.clip.track;
        it->clip.bars = juce::jmax (it->clip.bars, j.clip.bars);
        it->clip.notes.insert (it->clip.notes.end(), j.clip.notes.begin(), j.clip.notes.end());
    }
    jobs = std::move (merged);
    if (! fl.link().isOpen()) fl.connect();
    if (! fl.link().isOpen())
    {
        done (false, U ("No hay conexión con FL (") + FlProject::stateText (fl.getState()) + U ("). Mientras tanto puedes arrastrar las pistas o usar Guardar todo."));
        return;
    }
    running = true;

    struct Ctx
    {
        std::vector<Job> jobs;
        size_t i = 0;
        int pattern = -1;
        Last fresh;
        Done done;
        std::function<void()> step;
    };
    auto ctx = std::make_shared<Ctx>();
    ctx->jobs = std::move (jobs);
    ctx->done = std::move (done);
    juce::WeakReference<FlSender> weak (this);

    // Sin dueño (weak): lo mantienen vivo las respuestas que esperan, sin ciclo ctx -> step -> ctx.
    std::weak_ptr<Ctx> weakCtx = ctx;
    auto fail = [weak, weakCtx] (const juce::String& error)
    {
        auto ctx = weakCtx.lock();
        auto* self = weak.get();
        if (self == nullptr || ctx == nullptr) return;
        self->running = false;
        // Lo que ya se escribió se puede deshacer igual.
        if (! ctx->fresh.steps.empty() || ! ctx->fresh.rolls.empty()) { ctx->fresh.summary = U ("envío a medias"); self->last = ctx->fresh; }
        ctx->done (false, U ("Envío parado: ") + error);
    };

    ctx->step = [weak, weakCtx, fail]
    {
        auto ctx = weakCtx.lock();
        auto* self = weak.get();
        if (self == nullptr || ctx == nullptr) return;
        if (ctx->i >= ctx->jobs.size())
        {
            self->running = false;
            juce::StringArray names;
            for (auto& j : ctx->jobs) names.add (FlSend::labelFor (j.clip.track) + U (" → ") + juce::String (j.channel + 1) + ". " + j.channelName);
            ctx->fresh.summary = names.joinIntoString (", ");
            self->last = ctx->fresh;
            ctx->done (true, U ("Enviado a FL (pattern ") + juce::String (ctx->pattern) + "): " + ctx->fresh.summary);
            return;
        }
        const auto& job = ctx->jobs[ctx->i];
        self->progress (U ("Enviando ") + FlSend::labelFor (job.clip.track) + U (" al canal ") + juce::String (job.channel + 1) + " (" + job.channelName + ")...");
        std::map<int, int> steps;
        int total = 0;
        if (FlSend::toSteps (job.clip, steps, total))
        {
            // Pasos: leer lo que hay, escribir solo lo que cambia y guardarlo para Deshacer.
            juce::StringArray reads;
            for (int s = 0; s < total; ++s) reads.add ("call channels.getGridBit " + juce::String (job.channel) + " " + juce::String (s));
            auto readCmds = std::make_shared<juce::StringArray> (FlSend::batch (reads));
            auto replies = std::make_shared<juce::StringArray>();
            self->runAll (readCmds, 0, replies, [weak, ctx, fail, steps, total, replies] (bool ok, const juce::String& err)
            {
                auto* s2 = weak.get();
                if (s2 == nullptr) return;
                if (! ok) { fail (err); return; }
                std::vector<int> before;
                for (auto& r : *replies) for (int b : FlSend::parseBits (r)) before.push_back (b);
                if ((int) before.size() != total) before.clear();   // lectura rara: se apaga todo antes de escribir
                const auto& j = ctx->jobs[ctx->i];
                auto writes = std::make_shared<juce::StringArray> (FlSend::batch (FlSend::stepCalls (j.channel, ctx->pattern, before, steps, total)));
                s2->runAll (writes, 0, nullptr, [ctx, fail, before, steps, total] (bool ok2, const juce::String& err2)
                {
                    const auto& jj = ctx->jobs[ctx->i];
                    std::vector<int> was = before;
                    if (was.empty()) was.assign ((size_t) total, 0);
                    ctx->fresh.steps.push_back ({ jj.channel, was, steps });
                    if (! ok2) { fail (err2); return; }
                    ++ctx->i;
                    ctx->step();
                });
            });
            return;
        }
        // Piano roll: el script guarda lo que había (Deshacer) y pone las notas.
        const auto backup = backupFor (job.channel);
        const auto script = FlSend::sendScript (job.clip, FlSend::isDrumPiece (job.clip.track), backup, ackFile(), 0);
        self->runScript (job.channel, script, [ctx, fail, backup] (bool ok, const juce::String& err)
        {
            if (! ok) { fail (err); return; }
            ctx->fresh.rolls.push_back ({ ctx->jobs[ctx->i].channel, backup });
            ++ctx->i;
            ctx->step();
        });
    };

    progress (U ("Leyendo el pattern actual de FL..."));
    command ("call patterns.patternNumber", [weak, ctx, fail, copyPattern] (const FlLink::Reply& r)
    {
        auto* self = weak.get();
        if (self == nullptr) return;
        if (! r.ok) { fail (r.timeout ? U ("FL no ha respondido a tiempo") : r.text); return; }
        ctx->pattern = juce::jmax (1, r.text.trim().getIntValue());
        ctx->fresh.pattern = ctx->pattern;
        if (! copyPattern) { ctx->step(); return; }
        // Copia del pattern antes de escribir (activada por defecto): se clona y se vuelve al original.
        const auto p = juce::String (ctx->pattern);
        self->command ("multi call patterns.clonePattern " + p + " | call patterns.jumpToPattern " + p, [ctx, fail] (const FlLink::Reply& r2)
        {
            if (! r2.ok) { fail (r2.text); return; }
            ctx->step();
        });
    });
}

void FlSender::undo (Done done)
{
    if (running) { done (false, U ("Hay un envío en marcha.")); return; }
    if (! canUndo()) { done (false, U ("No hay ningún envío que deshacer.")); return; }
    if (! fl.link().isOpen()) fl.connect();
    if (! fl.link().isOpen()) { done (false, U ("No hay conexión con FL.")); return; }
    running = true;
    auto undoData = std::make_shared<Last> (last);
    juce::WeakReference<FlSender> weak (this);
    auto finish = [weak, done] (bool ok, const juce::String& err)
    {
        auto* self = weak.get();
        if (self == nullptr) return;
        self->running = false;
        if (ok) self->last = {};
        done (ok, ok ? U ("Último envío deshecho.") : U ("No se pudo deshacer del todo: ") + err);
    };
    juce::StringArray calls;
    for (auto& s : undoData->steps)
        calls.addArray (FlSend::undoStepCalls (s.channel, s.before, s.after));
    auto cmds = std::make_shared<juce::StringArray>();
    cmds->add ("call patterns.jumpToPattern " + juce::String (undoData->pattern));
    cmds->addArray (FlSend::batch (calls));
    progress (U ("Deshaciendo el último envío..."));
    runAll (cmds, 0, nullptr, [weak, undoData, finish] (bool ok, const juce::String& err)
    {
        auto* self = weak.get();
        if (self == nullptr) return;
        if (! ok) { finish (false, err); return; }
        auto i = std::make_shared<size_t> (0);
        auto next = std::make_shared<std::function<void()>>();
        std::weak_ptr<std::function<void()>> weakNext = next;
        *next = [weak, undoData, finish, i, weakNext]
        {
            auto* s2 = weak.get();
            auto me = weakNext.lock();
            if (s2 == nullptr || me == nullptr) return;
            if (*i >= undoData->rolls.size()) { finish (true, {}); return; }
            const auto& r = undoData->rolls[*i];
            s2->runScript (r.channel, FlSend::restoreScript (r.backup, ackFile(), 0), [finish, i, me] (bool ok2, const juce::String& e2)
            {
                if (! ok2) { finish (false, e2); return; }
                ++*i;
                (*me)();
            });
        };
        (*next)();
    });
}
