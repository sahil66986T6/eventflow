import React, { useEffect, useState } from 'react';
import { useNavigate, useParams } from 'react-router-dom';
import { AlertTriangle, CheckCircle2, Sparkles, ArrowLeft } from 'lucide-react';
import { apiFetch } from '../services/api';
import { EventItem, Venue } from '../types';
import { useToast } from '../context/ToastContext';

interface RecommendedVenue {
  id: number;
  name: string;
  location: string;
  capacity: number;
  fitsCapacity: boolean;
  available: boolean;
  recommended: boolean;
}

export const CreateEditEventPage: React.FC = () => {
  const { id } = useParams();
  const isEdit = Boolean(id);
  const navigate = useNavigate();
  const { showToast } = useToast();

  const [venues, setVenues] = useState<Venue[]>([]);
  const [title, setTitle] = useState('');
  const [description, setDescription] = useState('');
  const [category, setCategory] = useState('Technology');
  const [status, setStatus] = useState('PUBLISHED');
  const [venueId, setVenueId] = useState<number>(0);
  const [speakerName, setSpeakerName] = useState('');
  const [resourcesText, setResourcesText] = useState('Projector 4K');
  const [startTime, setStartTime] = useState('2026-12-20T10:00');
  const [endTime, setEndTime] = useState('2026-12-20T16:00');
  const [maxCapacity, setMaxCapacity] = useState(100);
  const [tierName, setTierName] = useState('Standard Pass');
  const [tierPrice, setTierPrice] = useState(99);

  const [conflicts, setConflicts] = useState<{ type: string; message: string }[]>([]);
  const [recVenues, setRecVenues] = useState<RecommendedVenue[]>([]);
  const [submitting, setSubmitting] = useState(false);

  useEffect(() => {
    apiFetch<{ venues: Venue[] }>('/api/venues').then((res) => {
      setVenues(res.venues);
      if (res.venues.length > 0 && !isEdit) setVenueId(res.venues[0].id);
    });

    if (isEdit) {
      apiFetch<{ event: EventItem }>(`/api/events/${id}`).then((res) => {
        const e = res.event;
        setTitle(e.title);
        setDescription(e.description);
        setCategory(e.category);
        setStatus(e.status);
        setVenueId(e.venueId);
        setSpeakerName(e.speakerName);
        setResourcesText(e.resources.join(', '));
        setStartTime(e.startTime.slice(0, 16));
        setEndTime(e.endTime.slice(0, 16));
        setMaxCapacity(e.maxCapacity);
      });
    }
  }, [id, isEdit]);

  const checkConflicts = async () => {
    if (!startTime || !endTime) return;
    const resources = resourcesText.split(',').map((s) => s.trim()).filter(Boolean);
    try {
      const res = await apiFetch<{
        hasConflicts: boolean;
        conflicts: { type: string; message: string }[];
        recommendedVenues: RecommendedVenue[];
      }>('/api/events/check-conflicts', {
        method: 'POST',
        body: JSON.stringify({
          excludeEventId: isEdit ? Number(id) : 0,
          venueId,
          speakerName,
          resources,
          startTime: startTime.length === 16 ? `${startTime}:00` : startTime,
          endTime: endTime.length === 16 ? `${endTime}:00` : endTime,
          expectedCapacity: maxCapacity,
        }),
      });
      setConflicts(res.conflicts);
      setRecVenues(res.recommendedVenues);
    } catch {
      // ignore
    }
  };

  useEffect(() => {
    if (venueId > 0) checkConflicts();
  }, [venueId, startTime, endTime, maxCapacity, speakerName]);

  const onSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    setSubmitting(true);
    const resources = resourcesText.split(',').map((s) => s.trim()).filter(Boolean);
    const payload = {
      title,
      description,
      category,
      status,
      venueId,
      speakerName,
      resources,
      startTime: startTime.length === 16 ? `${startTime}:00` : startTime,
      endTime: endTime.length === 16 ? `${endTime}:00` : endTime,
      maxCapacity: Number(maxCapacity),
      tiers: isEdit
        ? undefined
        : [{ name: tierName, description: 'General admission pass', price: Number(tierPrice), quantityTotal: Number(maxCapacity) }],
    };

    try {
      if (isEdit) {
        await apiFetch(`/api/events/${id}`, { method: 'PUT', body: JSON.stringify(payload) });
        showToast('Event updated successfully!', 'success');
        navigate(`/events/${id}`);
      } else {
        const res = await apiFetch<{ id: number }>('/api/events', { method: 'POST', body: JSON.stringify(payload) });
        showToast('Event created successfully!', 'success');
        navigate(`/events/${res.id}`);
      }
    } catch (err) {
      showToast(err instanceof Error ? err.message : 'Failed to save event', 'error');
    } finally {
      setSubmitting(false);
    }
  };

  return (
    <div className="max-w-4xl mx-auto space-y-6">
      <button onClick={() => navigate(-1)} className="inline-flex items-center gap-1.5 text-xs font-medium text-slate-500 hover:text-slate-900 dark:hover:text-white">
        <ArrowLeft className="w-3.5 h-3.5" /> Back
      </button>

      <div>
        <h1 className="text-2xl font-bold text-slate-900 dark:text-white">{isEdit ? 'Edit Event' : 'Create New Event'}</h1>
        <p className="text-sm text-slate-500">Automatic scheduling conflict detection & room-size recommendations enabled.</p>
      </div>

      {conflicts.length > 0 && (
        <div className="p-4 rounded-xl bg-rose-50 dark:bg-rose-950/40 border border-rose-200 dark:border-rose-800 space-y-1">
          <div className="flex items-center gap-2 text-rose-700 dark:text-rose-300 text-sm font-semibold">
            <AlertTriangle className="w-4 h-4" /> Scheduling Conflict Detected
          </div>
          {conflicts.map((c, i) => (
            <p key={i} className="text-xs text-rose-600 dark:text-rose-300">• [{c.type}] {c.message}</p>
          ))}
        </div>
      )}

      <form onSubmit={onSubmit} className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-6 space-y-5 shadow-sm">
        <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
          <div className="md:col-span-2">
            <label className="block text-xs font-medium mb-1">Event Title</label>
            <input required value={title} onChange={(e) => setTitle(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
          </div>

          <div className="md:col-span-2">
            <label className="block text-xs font-medium mb-1">Description</label>
            <textarea required rows={3} value={description} onChange={(e) => setDescription(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
          </div>

          <div>
            <label className="block text-xs font-medium mb-1">Category</label>
            <select value={category} onChange={(e) => setCategory(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800">
              {['Technology', 'Business', 'Design', 'Science', 'Music & Arts', 'Workshop', 'Networking'].map((c) => (
                <option key={c} value={c}>{c}</option>
              ))}
            </select>
          </div>

          <div>
            <label className="block text-xs font-medium mb-1">Status</label>
            <select value={status} onChange={(e) => setStatus(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800">
              <option value="DRAFT">DRAFT</option>
              <option value="PUBLISHED">PUBLISHED</option>
              {isEdit && <option value="ONGOING">ONGOING</option>}
              {isEdit && <option value="COMPLETED">COMPLETED</option>}
              {isEdit && <option value="CANCELLED">CANCELLED</option>}
            </select>
          </div>

          <div>
            <label className="block text-xs font-medium mb-1">Start Time</label>
            <input type="datetime-local" required value={startTime} onChange={(e) => setStartTime(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
          </div>

          <div>
            <label className="block text-xs font-medium mb-1">End Time</label>
            <input type="datetime-local" required value={endTime} onChange={(e) => setEndTime(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
          </div>

          <div>
            <label className="block text-xs font-medium mb-1">Expected Max Capacity</label>
            <input type="number" min={1} required value={maxCapacity} onChange={(e) => setMaxCapacity(Number(e.target.value))} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
          </div>

          <div>
            <label className="block text-xs font-medium mb-1">Venue</label>
            <select value={venueId} onChange={(e) => setVenueId(Number(e.target.value))} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800">
              {venues.map((v) => (
                <option key={v.id} value={v.id}>{v.name} (Cap: {v.capacity})</option>
              ))}
            </select>
          </div>

          <div>
            <label className="block text-xs font-medium mb-1">Lead Speaker</label>
            <input value={speakerName} onChange={(e) => setSpeakerName(e.target.value)} placeholder="Dr. Jane Doe" className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
          </div>

          <div>
            <label className="block text-xs font-medium mb-1">Shared Resources (comma-separated)</label>
            <input value={resourcesText} onChange={(e) => setResourcesText(e.target.value)} placeholder="Projector 4K, Live Stream Kit" className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
          </div>

          {!isEdit && (
            <>
              <div>
                <label className="block text-xs font-medium mb-1">Initial Ticket Tier Name</label>
                <input required value={tierName} onChange={(e) => setTierName(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
              </div>
              <div>
                <label className="block text-xs font-medium mb-1">Ticket Price ($)</label>
                <input type="number" min={0} step="0.01" required value={tierPrice} onChange={(e) => setTierPrice(Number(e.target.value))} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
              </div>
            </>
          )}
        </div>

        {/* Room-size Recommendations */}
        {recVenues.length > 0 && (
          <div className="pt-4 border-t border-slate-100 dark:border-slate-800">
            <div className="flex items-center gap-1.5 text-xs font-semibold text-slate-700 dark:text-slate-300 mb-2.5">
              <Sparkles className="w-3.5 h-3.5 text-indigo-600" /> Automatic Room-Size Recommendations (for {maxCapacity} attendees)
            </div>
            <div className="grid grid-cols-1 sm:grid-cols-3 gap-2.5">
              {recVenues.map((rv) => (
                <button
                  type="button"
                  key={rv.id}
                  onClick={() => setVenueId(rv.id)}
                  className={`p-3 rounded-xl border text-left text-xs transition-all ${
                    venueId === rv.id
                      ? 'border-indigo-600 bg-indigo-50/60 dark:bg-indigo-950/30'
                      : 'border-slate-200 dark:border-slate-700 hover:border-indigo-300'
                  }`}
                >
                  <div className="flex items-center justify-between">
                    <span className="font-semibold text-slate-900 dark:text-white">{rv.name}</span>
                    {rv.recommended && <CheckCircle2 className="w-3.5 h-3.5 text-emerald-500" />}
                  </div>
                  <p className="text-slate-500 mt-0.5">Cap: {rv.capacity} · {rv.available ? 'Available' : 'Conflict'}</p>
                  {rv.recommended && <span className="inline-block mt-1 text-[10px] font-semibold text-emerald-600">Best Fit</span>}
                </button>
              ))}
            </div>
          </div>
        )}

        <div className="flex justify-end gap-3 pt-2">
          <button type="button" onClick={() => navigate(-1)} className="px-4 py-2 rounded-lg border border-slate-200 dark:border-slate-700 text-sm font-medium">
            Cancel
          </button>
          <button type="submit" disabled={submitting} className="px-5 py-2 rounded-lg bg-indigo-600 hover:bg-indigo-700 text-white text-sm font-medium disabled:opacity-50">
            {submitting ? 'Saving...' : isEdit ? 'Save Changes' : 'Create Event'}
          </button>
        </div>
      </form>
    </div>
  );
};
